#pragma once

#include <windows.h>
#include "../lume_window_ids.h"
#include <algorithm>
#include <atomic>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <utility>
#include <vector>

namespace lume_glass {

class WakeSignal {
  std::atomic<unsigned long long> topology_{0};
  // Backdrop frames may be coalesced. A real input/update always preempts
  // a passive widget's wait, including when the backdrop never stops moving.
  HANDLE urgent_ = CreateEventW(nullptr,FALSE,FALSE,nullptr);
  HANDLE event_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
public:
  WakeSignal() {
    if (!event_ || !urgent_) {
      if(event_)CloseHandle(event_);
      if(urgent_)CloseHandle(urgent_);
      throw std::runtime_error("Cannot create glass wake event");
    }
  }
  ~WakeSignal() { CloseHandle(event_); CloseHandle(urgent_); }
  WakeSignal(const WakeSignal&) = delete;
  WakeSignal& operator=(const WakeSignal&) = delete;
  HANDLE Handle() const { return event_; }
  // A captured video frame changes pixels, not the desktop Z order.
  unsigned long long Topology() const { return topology_.load(std::memory_order_relaxed); }
  void InvalidateSources() { topology_.fetch_add(1,std::memory_order_relaxed); Notify(); }
  HANDLE Urgent() const { return urgent_; }
  void Notify() const { SetEvent(urgent_); SetEvent(event_); }
  void Backdrop() const { SetEvent(event_); }
};

// A layer owns its subscription. A capture callback owns only this fanout, so
// callbacks cannot retain a scene or touch a destroyed capture/window object.
class FrameNotifications {
public:
  struct Subscription { std::shared_ptr<WakeSignal> signal; };
private:
  std::mutex mutex_;
  std::atomic<bool> arrived_{true};
  std::vector<std::weak_ptr<Subscription>> subscribers_;
public:
  std::shared_ptr<Subscription> Subscribe(const std::shared_ptr<WakeSignal>& signal) {
    auto subscription = std::make_shared<Subscription>();
    subscription->signal = signal;
    std::lock_guard<std::mutex> lock(mutex_);
    subscribers_.erase(std::remove_if(subscribers_.begin(), subscribers_.end(),
        [](const auto& subscriber) { return subscriber.expired(); }), subscribers_.end());
    subscribers_.push_back(subscription);
    return subscription;
  }
  // WGC delivers one pool notification for all lenses that sample this HWND.
  // Only the consumer holding the dequeue lease needs to poll the pool.
  void Arrived() {
    if (!arrived_.exchange(true,std::memory_order_acq_rel)) Notify();
  }
  bool TakeArrival() { return arrived_.exchange(false,std::memory_order_acq_rel); }
  void Notify() {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto it = subscribers_.begin(); it != subscribers_.end();) {
      if (auto subscription = it->lock()) { subscription->signal->Backdrop(); ++it; }
      else it = subscribers_.erase(it);
    }
  }
};

class WindowEvents {
  // Install one out-of-context hook per process. It belongs to an existing
  // pumped material thread and is handed off if that surface goes away.
  inline static std::mutex mutex_;
  inline static std::vector<WindowEvents*> clients_;
  inline static std::atomic<bool> listening_{false};
  inline static thread_local WindowEvents* current_ = nullptr;
  HWINEVENTHOOK hook_ = nullptr;
  static bool IsDesktopIconWindow(HWND window) {
    for (HWND current = window; current; current = GetParent(current)) {
      wchar_t name[64]{};
      GetClassNameW(current, name, ARRAYSIZE(name));
      if (wcscmp(name, L"SHELLDLL_DefView") == 0 ||
          wcscmp(name, L"SysListView32") == 0 ||
          wcscmp(name, L"Progman") == 0 || wcscmp(name, L"WorkerW") == 0)
        return true;
    }
    return false;
  }
  std::shared_ptr<WakeSignal> signal_;
  static void CALLBACK OnEvent(HWINEVENTHOOK, DWORD event, HWND window, LONG object,
      LONG child, DWORD, DWORD) {
    if (!current_) return;
    if (event != EVENT_OBJECT_CREATE && event != EVENT_OBJECT_DESTROY &&
        event != EVENT_OBJECT_SHOW && event != EVENT_OBJECT_HIDE &&
        event != EVENT_OBJECT_REORDER && event != EVENT_OBJECT_LOCATIONCHANGE) return;
    const bool wholeWindowEvent = object == OBJID_WINDOW && child == CHILDID_SELF;
    const bool desktopIconEvent = object == OBJID_CLIENT && IsDesktopIconWindow(window);
    if (!wholeWindowEvent && !desktopIconEvent) return;
    if (window && GetPropW(window, lume::window_ids::GlassSurfaceOwnerProp)) return;
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto* client:clients_)client->signal_->InvalidateSources();
  }
public:
  explicit WindowEvents(std::shared_ptr<WakeSignal> signal) : signal_(std::move(signal)) {
    { std::lock_guard<std::mutex> lock(mutex_);clients_.push_back(this); }
    EnsureListener();
  }
  void EnsureListener() {
    if(listening_.load()||GetTickCount64()<retry_)return;
    bool expected=false;
    if(!listening_.compare_exchange_strong(expected,true))return;
    current_=this;
    hook_=SetWinEventHook(EVENT_OBJECT_CREATE,EVENT_OBJECT_LOCATIONCHANGE,nullptr,
        OnEvent,0,0,WINEVENT_OUTOFCONTEXT);
    if(!hook_){current_=nullptr;retry_=GetTickCount64()+1000;listening_=false;}
  }
  ~WindowEvents() {
    if(hook_){current_=nullptr;UnhookWinEvent(hook_);}
    std::lock_guard<std::mutex> lock(mutex_);
    clients_.erase(std::remove(clients_.begin(),clients_.end(),this),clients_.end());
    if(hook_){
      listening_=false;
      for(auto* client:clients_)client->signal_->InvalidateSources();
    }
  }
  ULONGLONG retry_=0;
  WindowEvents(const WindowEvents&) = delete;
  WindowEvents& operator=(const WindowEvents&) = delete;
  bool Available() const { return listening_.load(); }
};

}  // namespace lume_glass
