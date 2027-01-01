#include "core/application_settings/update_routes.h"
#include "apps/shell/application_settings_session.h"
#include "platform/windows/application_settings/application_settings_ports.h"
#include "vendor/nlohmann/json.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <atomic>
using namespace lume::application_settings;
using namespace lume::shell;
using lume::ui::ApplicationSettingsAction;
namespace windows = lume::platform::windows;
namespace {
void Check(bool value, const char* why) { if (!value) throw std::runtime_error(why); }
const std::string manifest = R"({"version":"1.2.0","runtime":"native-win32","channel":"cove-x64","downloadUrl":"https://github.com/liujianhong007-max/CoveDesktop/releases/download/v1.2.0/CoveDesktop-1.2.0-x64-Full-Setup.exe","sha256":"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad","size":3})";
struct File final : IPreferencesFile {
    FileRead Read() override { return {ReadStatus::Loaded, EncodePreferences({"en", true, false})}; }
    bool WriteAtomically(const std::string&) override { return true; }
};
struct Startup final : IStartupRegistration {
    bool Read(StartupEntry& out) override { out = {}; return true; }
    bool Write(const StartupEntry&) override { return true; }
};
struct Transport final : IUpdateTransport {
    ManifestResponse Fetch(const Cancellation&) override { return {manifest, {}}; }
};
struct Installer final : IUpdateInstaller {
    std::atomic<int> downloads{0}, launches{0};
    bool failDownload = false, failLaunch = false;
    std::atomic<bool> pause{false}, entered{false};
    PreparedUpdate Download(const ManifestResult& release, const Cancellation& cancel, const std::function<void(int)>& progress) override {
        ++downloads; entered = true;
        Check(release.installer.size == 3, "only the native validated descriptor reaches the downloader");
        progress(33);Sleep(30);
        while (pause && !cancel.cancelled) Sleep(1);
        if (cancel.cancelled) return {{}, "update-cancelled"};
        if (failDownload) return {{}, "update-checksum"};
        progress(100);return {L"C:\\Temp\\verified-fixture.exe", {}};
    }
    std::string Launch(const PreparedUpdate& prepared, const ManifestResult&, const std::wstring& directory) override {
        ++launches;
        Check(prepared.path == L"C:\\Temp\\verified-fixture.exe" && directory == L"C:\\Lume",
              "installer uses only the prepared file and the existing application directory");
        return failLaunch ? "update-install-cancelled" : "";
    }
};
template<class Predicate> bool Pump(Predicate done) {
    const auto deadline = GetTickCount64() + 5000;
    do {
        MSG msg{};while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {TranslateMessage(&msg);DispatchMessageW(&msg);}
        if (done()) return true;
        Sleep(1);
    } while (GetTickCount64() < deadline);
    return false;
}
void Pipeline(bool failedDownload, bool failedLaunch, bool cancel) {
    auto installer = std::make_shared<Installer>();
    installer->failDownload = failedDownload;installer->failLaunch = failedLaunch;installer->pause = cancel;
    ApplicationSettingsOptions options;options.verification = true;
    options.testPorts = {std::make_shared<File>(),std::make_shared<Startup>(),std::make_shared<Transport>(),L"C:\\Lume\\LumeShell.exe",installer};
    bool sawProgress = false;
    ApplicationSettingsSession session(nullptr, options, [&](const std::wstring& text) {
        const auto json = nlohmann::json::parse(text);
        sawProgress |= json["update"]["status"] == "downloading" && json["update"]["progress"] == 33;
    }, [](bool) {return true;});
    Check(session.RequestUpdateCheck(true) && Pump([&] {return !session.HasWork();}), "manifest check completes");
    Check(nlohmann::json::parse(session.State())["update"]["status"] == "available", "available action is public");
    session.HandlePage({ApplicationSettingsAction::DownloadUpdate});
    if (cancel) {
        Check(Pump([&] {return installer->entered.load();}), "download starts before cancellation");
        session.JoinShutdown();Check(installer->launches == 0, "shutdown never launches an installer");return;
    }
    Check(Pump([&] {return !session.HasWork();}), "download/install completion returns to UI");
    const auto state = nlohmann::json::parse(session.State());
    Check(sawProgress && installer->downloads == 1, "native progress is delivered without duplicate downloads");
    if (failedDownload) Check(installer->launches == 0 && state["error"] == "update-checksum", "failed verification never launches");
    else if (failedLaunch) {
        Check(installer->launches == 1 && state["update"]["status"] == "ready", "cancelled UAC retains verified file for retry");
        installer->failLaunch = false;session.HandlePage({ApplicationSettingsAction::InstallUpdate});
        Check(Pump([&] {return !session.HasWork();}) && installer->downloads == 1 && installer->launches == 2,
              "retry installation reuses the verified package");
    } else Check(installer->launches == 1 && state["update"]["status"] == "installing", "explicit download action launches installation after verification");
    session.JoinShutdown();
}
}
int main(int argc, char** argv) {
    try {
        if (argc == 6 && std::string(argv[1]) == "--verify-delta") {
            std::ifstream stream(argv[2], std::ios::binary);
            std::string envelope((std::istreambuf_iterator<char>(stream)), {});
            auto payload = windows::VerifiedUpdatePayload(envelope);
            Check(!payload.empty(), "signed release manifest");
            auto candidate = EvaluateManifest(payload, argv[3]);
            Check(candidate.delta.size > 0 && candidate.delta.size < candidate.installer.size, "eligible delta");
            candidate.installer = candidate.delta;
            Check(windows::VerifyApplicationUpdateFile(std::filesystem::path(argv[4]).wstring(), candidate), "real patch");
            Check(!windows::VerifyApplicationUpdateFile(std::filesystem::path(argv[5]).wstring(), candidate), "corrupt patch");
            auto changed = nlohmann::json::parse(envelope);
            changed["payload"] = payload + " ";
            Check(windows::VerifiedUpdatePayload(changed.dump()).empty(), "tampered manifest");
            std::cout << "Verified release, patch, tamper rejection" << std::endl;
            return 0;
        }
        const auto release = EvaluateManifest(manifest);
        {
            Cancellation stop;
            std::vector<bool> order;
            auto response=routes::TryBoth(stop,[&](bool domestic)->ManifestResponse{
                order.push_back(domestic);
                return domestic ? ManifestResponse{{},"update-manifest"} : ManifestResponse{manifest,{}};
            });
            Check(response.body==manifest && order==std::vector<bool>{true,false},"invalid primary feed falls back to GitHub");
            order.clear();
            auto file=routes::TryBoth(stop,[&](bool domestic)->PreparedUpdate{
                order.push_back(domestic);
                return domestic ? PreparedUpdate{{},"update-checksum"} : PreparedUpdate{L"verified",{}};
            });
            Check(file.path==L"verified" && order.size()==2,"corrupt first download switches only once");
            for(const auto* code : {"","update-cache","update-cancelled"}){
                int attempts=0;
                routes::TryBoth(stop,[&](bool)->PreparedUpdate{ ++attempts;return {{},code}; });
                Check(attempts==1,"no second download for success, local errors or cancellation");
            }
            stop.cancelled=true;
            routes::TryBoth(stop,[](bool)->ManifestResponse{throw std::runtime_error("cancelled request made network call");});
            Check(routes::Asset("1.2.0",true)=="https://cnb.cool/menghuangongdian/Covedesktop/-/releases/download/v1.2.0/CoveDesktop-1.2.0-x64-Full-Setup.exe"
                && routes::Asset("1.2.0",false)==release.installer.url,"deterministic mirror URLs");
        }
        std::string signedFeed=R"({"payload":"{\"version\":\"1.1.7.27\"}","signature":"6746808B7E6D40502414919A7DF3A0F5191DA1AAEB009EE79BFEF098C7D97C15A6EC4021318489AA9B01E24991112A99BB73702190DE757750B7EBD4CAE990DF"})";
        Check(windows::VerifiedUpdatePayload(signedFeed)==R"({"version":"1.1.7.27"})","verify release signature");
        signedFeed[signedFeed.find("27")]='9';
        Check(windows::VerifiedUpdatePayload(signedFeed).empty()&&windows::VerifiedUpdatePayload(manifest).empty(),"reject altered or unsigned feed");
        Check(release.update.status == "available", "test manifest is valid");
        const auto root = std::filesystem::temp_directory_path() / ("LumeUpdateTest-" + std::to_string(GetCurrentProcessId()));
        std::filesystem::create_directory(root);
        const auto path = root / "fixture.exe";
        {std::ofstream file(path, std::ios::binary);file << "abc";}
        Check(windows::VerifyApplicationUpdateFile(path.wstring(), release), "valid file passes size and SHA256");
        {std::ofstream file(path, std::ios::binary);file << "abd";}
        Check(!windows::VerifyApplicationUpdateFile(path.wstring(), release), "same-size corruption fails verification");
        {std::ofstream file(path, std::ios::binary);file << "abcd";}
        Check(!windows::VerifyApplicationUpdateFile(path.wstring(), release), "wrong length fails verification");
        std::filesystem::remove(path);std::filesystem::remove(root);
        auto inert = windows::CreateApplicationUpdateInstaller(true);Cancellation cancellation;
        Check(inert->Download(release, cancellation, {}).error == "update-verification" &&
              inert->Launch({L"C:\\unknown.exe",{}}, release,L"C:\\Lume") == "update-verification", "verification adapter never downloads or runs software");
        Pipeline(false,false,false);Pipeline(true,false,false);Pipeline(false,true,false);Pipeline(false,false,true);
        if (argc > 1 && std::string(argv[1]) == "--live") {
            auto feed=windows::CreateApplicationUpdateTransport(false)->Fetch(cancellation);
            Check(feed.error.empty(), ("live feed failed "+feed.error).c_str());
            auto live=EvaluateManifest(feed.body,"1.1.7.27");
            Check(live.update.status=="available","signed public feed can update 27");
            auto downloader = windows::CreateApplicationUpdateInstaller(false);
            const auto result = downloader->Download(live,cancellation,{});
            if (!result.error.empty()) std::cerr << "LIVE_ERROR=" << result.error << '\n';
            Check(result.error.empty() && windows::VerifyApplicationUpdateFile(result.path,live), "real CDN native downloader verifies the published package");
            std::cout << "LIVE download and hash verification passed; installer was not launched\n";
        }
        std::cout << "native direct update pipeline passed\n";return 0;
    } catch(const std::exception& error) {std::cerr << "FAIL: " << error.what() << '\n';return 1;}
}
