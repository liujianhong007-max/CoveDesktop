// Included in desktop_application.cpp after DesktopApplication::State.
// Keep session ownership and all persistence in the shell's existing actors.
NativeScreen DesktopApplication::State::BuildNative(Pane pane){
    using R=ControlRow;using C=ui::PageCommand;using M=ManagerPage;
    using Json=nlohmann::json;using A=ui::WallpaperAction;
    NativeScreen view;
    auto& rows=view.rows;
    auto more=[this](M target){return [this,target]{OpenWeb(target);};};
    auto go=[this](Pane target){return [this,target]{native.Select(target);};};
    auto read=[](const std::wstring& message){
        auto j=Json::parse(Utf8(message),nullptr,false);
        return j.is_object()?std::move(j):Json::object();
    };
    auto group=[&](const wchar_t* label){rows.emplace_back(R::Group,label);};
    auto link=[&](std::wstring name,std::wstring hint,R::Run run){
        rows.emplace_back(R::Action,name,hint,std::move(run));
    };
    auto toggle=[&](const Json& s,const char* field,const wchar_t* name,C enable,C disable,
                    std::wstring note={},R::Run detail={}){
        auto it=s.find(field);
        if(it==s.end()||!it->is_boolean()){
            if(detail)link(name,L"打开详细设置",detail);
            else rows.emplace_back(R::Info,name,L"暂时无法读取");
            return;
        }
        const bool on=it->get<bool>();
        rows.emplace_back(R::Switch,name,note,[this,on,enable,disable]{Dispatch(on?disable:enable);},on,detail);
    };
    auto alwaysHide=[&](const Json& state,R::Run detail={}){
        const bool on=state.value("enabled",false)&&state.value("fullyHidden",false);
        const auto hint=on?L"已锁定隐藏 · 关闭后恢复双击切换":
            state.value("enabled",false)?L"可双击桌面空白处切换":L"仅隐藏 Windows 图标，保留桌面收纳";
        rows.emplace_back(R::Switch,L"始终隐藏桌面图标",hint,[this,on]{
            Dispatch(on?C::IconsFullyHiddenOff:C::IconsFullyHiddenOn);
        },on,detail);
    };
    auto warn=[&](const Json& j){
        if(j.contains("error")&&j["error"].is_string()&&!j["error"].get_ref<const std::string&>().empty())
            rows.emplace_back(R::Info,L"操作提示",Wide(j["error"].get<std::string>()));
    };
    auto advanced=[&](M target,const wchar_t* name=L"更多设置"){view.advanced=more(target);view.advancedName=name;};
    const auto policy=[this]{Tray(TrayAction::WallpaperPerformance);};
    if(pane==Pane::Home){
        advanced(M::Home,L"完整管理器");
        rows.emplace_back(R::Hero,L"泊岸桌面",L"浏览照片和动态壁纸   ›",go(Pane::Wallpaper));
        rows.back().art=L"lake";
        group(L"桌面管理");
        toggle(read(dock.State()),"enabled",L"Dock 栏",C::DockEnable,C::DockDisable,L"启动台与运行中的应用",go(Pane::Dock));
        toggle(read(dynamicIsland.State()),"enabled",L"灵动岛",C::IslandEnable,C::IslandDisable,L"音乐、待办与通知",go(Pane::Island));
        toggle(read(organizer.State()),"enabled",L"桌面收纳",C::OrganizerEnable,C::OrganizerDisable,L"图标、文件与分类",go(Pane::Organizer));
        alwaysHide(read(desktopIcons.State()),go(Pane::Icons));
        group(L"个性化");
        link(L"桌面组件",L"选择时间、天气、日历和其他组件",go(Pane::Widgets));
        link(L"布局方案",L"切换主屏布局或撤回上一次调整",go(Pane::Layouts));
    }else if(pane==Pane::Wallpaper){
        advanced(M::LocalWallpaper,L"完整壁纸库");
        const auto j=read(wallpaper.NativeState());
        const auto displays=j.value("displays",Json::array());
        const auto library=j.value("library",Json::array());
        warn(j);
        if(displays.empty()){rows.emplace_back(R::Info,L"正在读取显示器",L"按 F5 刷新");return view;}
        auto findDisplay=[&](const std::string& id){
            return std::find_if(displays.begin(),displays.end(),[&](const Json& d){return d.value("id","")==id;});
        };
        auto current=findDisplay(nativeDisplay);
        if(current==displays.end()){
            current=std::find_if(displays.begin(),displays.end(),[](const Json& d){return d.value("primary",false);});
            if(current==displays.end())current=displays.begin();
            nativeDisplay=current->at("id").get<std::string>();
        }
        const auto screen=std::stoull(nativeDisplay);
        auto wall=[this,screen](A action,std::string id={},bool flag=false){
            return [this,action,id,screen,flag]{
                ui::WallpaperPageCommand cmd;cmd.action=action;cmd.id=id;cmd.display=screen;cmd.flag=flag;
                wallpaper.HandlePage(cmd,native.Handle());
            };
        };
        const auto& d=*current;
        const auto selected=d.value("wallpaperId","");
        const auto state=d.value("state","");
        std::wstring title=d.value("primary",false)?L"主显示器":L"副显示器";
        title+=L"    "+std::to_wstring(d.value("width",0))+L" × "+std::to_wstring(d.value("height",0));
        const auto displayName=L"显示器 "+std::to_wstring(std::distance(displays.begin(),current)+1)+L" / "+std::to_wstring(displays.size());
        const auto next=std::next(current)==displays.end()?displays.begin():std::next(current);
        if(displays.size()>1)link(title,displayName+L"   ·   点击切换显示器",[this,id=next->value("id","")]{nativeDisplay=id;});
        else rows.emplace_back(R::Info,title,displayName);
        if(!selected.empty()){
            auto item=std::find_if(library.begin(),library.end(),[&](const Json& v){return v.value("id","")==selected;});
            const auto name=item!=library.end()?Wide(item->value("title","")):L"当前壁纸";
            if(d.value("autoPaused",false))link(name,L"已按播放策略暂停，查看壁纸性能",policy);
            else if(state=="playing"||state=="paused")
                link(name,state=="playing"?L"正在播放   ·   点击暂停":L"已暂停   ·   点击继续",wall(state=="playing"?A::Pause:A::Resume));
            else rows.emplace_back(R::Info,name,state=="failed"?L"播放失败":L"已停止");
        }
        group(L"泊岸精选   ·   点击应用到当前显示器");
        struct Art{const char* id;const wchar_t* title;const wchar_t* genre;const wchar_t* file;};
        for(const Art& pic:std::initializer_list<Art>{
             {"alpine",L"远山",L"摄影",L"alpine"},
             {"lake",L"镜湖",L"摄影",L"lake"},{"glacier",L"冰川银河",L"摄影",L"glacier"},
             {"desert",L"沙海星河",L"摄影",L"desert"},{"sunset",L"晴日海岸",L"动态视频",L"tide"},
             {"lights",L"极夜光幕",L"动态视频",L"aurora"}}){
            rows.emplace_back(R::Picture,pic.title,pic.genre,wall(A::Studio,pic.id));rows.back().art=pic.file;
        }
        group(L"我的壁纸");
        link(L"导入文件",L"选择图片或视频",wall(A::Import));
        link(L"导入文件夹",L"添加当前目录内最多 32 个文件",wall(A::ImportFolder));
        link(L"壁纸性能",L"暂停条件与多屏播放策略",policy);
        if(!selected.empty()){
            const bool cover=d.value("fit","")=="cover";
            rows.emplace_back(R::Switch,L"填满屏幕",L"关闭后按原始比例完整显示",wall(A::Fit,{},!cover),cover);
            link(L"停止当前壁纸",L"只影响选中的显示器",wall(A::Stop));
        }
        for(const auto& item:library){
            const auto id=item.value("id","");auto name=Wide(item.value("title",""));
            if(item.value("missing",false)||id.empty())continue;
            link(name,id==selected?L"当前显示器正在使用":L"应用到当前显示器",wall(A::Apply,id));
        }
    }else if(pane==Pane::Widgets){
        advanced(M::WidgetGallery,L"款式与套装");
        group(L"桌面上显示的组件   ·   点击齿轮调整款式");
        auto widget=[&](const std::wstring& raw,const wchar_t* name,C yes,C no,M target){
            toggle(read(raw),"enabled",name,yes,no,{},more(target));
        };
        toggle(Json{{"enabled",clock->Snapshot().enabled}},"enabled",L"时间",C::ClockEnable,C::ClockDisable,{},more(M::Clock));
        toggle(Json{{"enabled",calendar->Snapshot().enabled}},"enabled",L"日历",C::CalendarEnable,C::CalendarDisable,{},more(M::Calendar));
        widget(weather.State(),L"天气",C::WeatherEnable,C::WeatherDisable,M::Weather);
        widget(todayTodo.State(),L"待办清单",C::TodayTodoEnable,C::TodayTodoDisable,M::TodayTodo);
        widget(almanac.State(),L"黄历",C::AlmanacEnable,C::AlmanacDisable,M::Almanac);
        widget(performance.State(),L"系统性能",C::PerformanceEnable,C::PerformanceDisable,M::Performance);
        widget(spectrum.State(),L"声音频谱",C::SpectrumEnable,C::SpectrumDisable,M::Spectrum);
        widget(pomodoro.State(),L"番茄钟",C::PomodoroEnable,C::PomodoroDisable,M::Pomodoro);
        widget(countdown.State(),L"倒数日",C::CountdownEnable,C::CountdownDisable,M::Countdown);
        widget(moments.State(),L"时光",C::MomentsEnable,C::MomentsDisable,M::Moments);
        const auto active=read(garden.State()).value("enabled",false);
        rows.emplace_back(R::Switch,L"Token 花园",L"",[this,active]{
            auto value=Json{{"version",1},{"scope","glass-settings"},{"action","garden"},{"value",!active}};
            if(auto result=garden.Command(Wide(value.dump())))Post(*result);
        },active);
        link(L"音乐组件",L"黑胶唱片和媒体控制",more(M::MusicDesktop));
    }else if(pane==Pane::Layouts){
        advanced(M::WidgetGallery,L"管理方案");
        auto layout=[this](std::string op,std::string id={}){
            Json msg={{"scope","glass-settings"},{"action","desktopLayouts"},{"version",1},{"op",op}};
            if(!id.empty())msg["id"]=id;
            return DesktopLayoutReply(Wide(msg.dump()),options.glassSettingsPath,[this]{return LayoutSurface();});
        };
        const auto reply=read(layout("snapshot").value_or(L""));
        const auto active=reply.value("active","");
        const std::map<std::string,std::wstring> names={{"original",L"双岸留白"},{"desk",L"专注工位"},
            {"journal",L"晨间手帐"},{"stage",L"声波舞台"},{"gallery",L"壁纸画廊"}};
        group(L"主屏布局   ·   保留样式与内容");
        auto apply=[this,layout,read](const std::string& op,const std::string& id){
            auto response=layout(op,id);
            const auto result=read(response.value_or(L"")).value("result","");
            if(result!="applied"&&result!="undone")
                MessageBoxW(native.Handle(),result=="fit"?L"这个布局不适合当前显示器或组件尺寸。":L"布局调整未完成，请在管理方案中查看。",L"泊岸桌面",MB_OK|MB_ICONINFORMATION);
        };
        for(const auto& plan:reply.value("items",Json::array())){
            const auto id=plan.value("id","");
            auto name=names.count(id)?names.at(id):Wide(plan.value("name",""));
            rows.emplace_back(R::Plan,name,active==id?L"正在使用":L"应用布局",[apply,id]{apply("apply",id);},active==id);
            for(const auto& rect:plan.at("rects"))rows.back().blocks.push_back(RECT{rect.at(0).get<LONG>(),rect.at(1).get<LONG>(),rect.at(2).get<LONG>(),rect.at(3).get<LONG>()});
        }
        if(rows.size()==1)rows.emplace_back(R::Info,L"暂无可调整的主屏组件",L"先在桌面组件里开启一个组件");
        if(reply.value("canUndo",false))link(L"撤回上次调整",L"",[apply]{apply("undo","");});
        link(L"保存及管理自定义布局",L"",more(M::WidgetGallery));
    }else if(pane==Pane::Dock){
        advanced(M::Dock);auto j=read(dock.State());warn(j);
        toggle(j,"enabled",L"启用 Dock 栏",C::DockEnable,C::DockDisable);
        group(L"外观与操作");
        toggle(j,"reflection",L"图标倒影",C::DockReflectionOn,C::DockReflectionOff);
        toggle(j,"launchpadEnabled",L"启动台",C::DockLaunchpadEnable,C::DockLaunchpadDisable);
        toggle(j,"showRunning",L"运行中的应用",C::DockShowRunningOn,C::DockShowRunningOff);
        toggle(j,"runningPreview",L"运行窗口预览",C::DockRunningPreviews,C::DockRunningIcons);
        toggle(j,"keepWeixinInTray",L"微信收起后保留在运行区",C::DockKeepWeixinOn,C::DockKeepWeixinOff);
        group(L"窗口动画");
        toggle(j,"animation",L"缩放动画",C::DockAnimationOn,C::DockAnimationOff);
        toggle(j,"animateRestore",L"还原窗口",C::DockAnimateRestoreOn,C::DockAnimateRestoreOff);
        toggle(j,"animateLaunch",L"打开应用",C::DockAnimateLaunchOn,C::DockAnimateLaunchOff);
        toggle(j,"animateClose",L"关闭窗口",C::DockAnimateCloseOn,C::DockAnimateCloseOff);
    }else if(pane==Pane::Menu){
        advanced(M::TopBar);const auto j=read(dock.State());warn(j);
        toggle(j,"topBar",L"启用顶部菜单栏",C::TopBarOn,C::TopBarOff);
        group(L"显示范围");
        toggle(j,"topBarAll",L"所有显示器",C::TopBarAllOn,C::TopBarAllOff);
        toggle(j,"topBarReserve",L"保留顶部工作区",C::TopBarReserveOn,C::TopBarReserveOff,L"让最大化窗口避开菜单栏");
        toggle(j,"topBarFullscreen",L"全屏时隐藏",C::TopBarFullscreenOn,C::TopBarFullscreenOff);
        group(L"菜单项目");
        toggle(j,"topBarApps",L"应用菜单",C::TopBarAppsOn,C::TopBarAppsOff);
        toggle(j,"topBarWallpaper",L"壁纸快捷入口",C::TopBarWallpaperOn,C::TopBarWallpaperOff);
        toggle(j,"topBarWidgets",L"组件快捷入口",C::TopBarWidgetsOn,C::TopBarWidgetsOff);
    }else if(pane==Pane::Island){
        advanced(M::DynamicIsland);const auto j=read(dynamicIsland.State());warn(j);
        toggle(j,"enabled",L"启用灵动岛",C::IslandEnable,C::IslandDisable);
        group(L"位置与显示");
        toggle(j,"locked",L"锁定位置",C::IslandLock,C::IslandUnlock);
        toggle(j,"autoHide",L"自动隐藏",C::IslandAutoHideOn,C::IslandAutoHideOff);
        toggle(j,"hideFullscreen",L"全屏时隐藏",C::IslandHideFullscreenOn,C::IslandHideFullscreenOff);
        toggle(j,"topmost",L"始终置顶",C::IslandTopmostOn,C::IslandTopmostOff);
        toggle(j,"hover",L"悬停展开",C::IslandHoverOn,C::IslandHoverOff);
        link(L"通知与小组件",L"管理音乐、通知、待办和剪贴板",more(M::DynamicIsland));
    }else if(pane==Pane::Organizer){
        advanced(M::Organizer);const auto j=read(organizer.State());warn(j);
        toggle(j,"enabled",L"桌面收纳",C::OrganizerEnable,C::OrganizerDisable,L"将桌面图标和文件分组");
        group(L"图标与标签");
        toggle(j,"showNames",L"显示名称",C::OrganizerShowNamesOn,C::OrganizerShowNamesOff);
        toggle(j,"darkLabels",L"深色文字",C::OrganizerDarkLabelsOn,C::OrganizerDarkLabelsOff);
        link(L"收纳区域",L"管理收纳区域、尺寸与材质",more(M::Organizer));
        link(L"桌面图标隐藏",L"",go(Pane::Icons));
    }else if(pane==Pane::Taskbar){
        advanced(M::Taskbar);const auto j=read(taskbar.State());warn(j);
        toggle(j,"enabled",L"任务栏美化",C::TaskbarEnable,C::TaskbarDisable,j.value("applying",false)?L"正在应用…":L"管理 Windows 自带任务栏");
        toggle(j,"transparentTaskbar",L"透明任务栏",C::TaskbarTransparentOn,C::TaskbarTransparentOff);
        toggle(j,"autoHideTaskbar",L"隐藏任务栏",C::TaskbarAutoHideOn,C::TaskbarAutoHideOff);
        if(j.value("autoHideTaskbar",false)){
            const bool full=j.value("hideBehavior","")=="fully-hidden";
            rows.emplace_back(R::Switch,L"完全隐藏",L"关闭后移到屏幕边缘可唤出",[this,full]{Dispatch(full?C::TaskbarHideAuto:C::TaskbarHideFully);},full);
        }
        link(L"Dock 栏",L"管理常用应用和运行窗口",go(Pane::Dock));
    }else if(pane==Pane::Icons){
        advanced(M::Icons);const auto j=read(desktopIcons.State());warn(j);
        toggle(j,"enabled",L"管理 Windows 桌面图标",C::IconsEnable,C::IconsDisable,L"桌面收纳框可在「桌面收纳」单独关闭");
        alwaysHide(j);
        toggle(j,"enableAutoHide",L"自动隐藏",C::IconsAutoHideOn,C::IconsAutoHideOff);
        toggle(j,"showIconsOnAnyInput",L"键盘或鼠标输入时显示",C::IconsRestoreOn,C::IconsRestoreOff);
    }else{
        advanced(M::ApplicationSettings);
        auto prefs=applicationSettings.Preferences();
        using Setting=ui::ApplicationSettingsAction;
        auto change=[this](Setting setting,bool value){
            return [this,setting,value]{
                ui::ApplicationSettingsPageCommand cmd;cmd.action=setting;cmd.flag=value;
                if(auto result=applicationSettings.HandlePage(cmd,native.Handle()))Post(*result);
            };
        };
        group(L"通用");
        rows.emplace_back(R::Switch,L"开机启动",L"登录 Windows 后在后台运行",change(Setting::Autostart,!prefs.autostart),prefs.autostart);
        rows.emplace_back(R::Switch,L"更新提醒",L"发现新版本时通知我",change(Setting::UpdateReminders,!prefs.updateReminders),prefs.updateReminders);
        link(L"壁纸性能",L"暂停条件与多屏播放策略",policy);
        link(L"外观、语言与存储",L"",more(M::ApplicationSettings));
        group(L"支持");
        link(L"导出诊断报告",L"",[this]{Tray(TrayAction::ExportDiagnostics);});
        link(L"关于泊岸桌面",L"1.1.7.34   ·   检查更新",more(M::About));
    }
    return view;
}