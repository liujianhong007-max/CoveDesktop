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
    auto choices=[&]() -> R& {rows.emplace_back(R::Choices,L"",L"");return rows.back();};
    auto send=[this](const std::wstring& command){
        const auto c=ui::ParsePageCommand(L"v1|"+command);
        if(c!=C::Invalid)Dispatch(c);
    };
    auto adjust=[&](const wchar_t* label,const Json& data,const char* field,std::wstring prefix,
                    std::initializer_list<int> values,std::wstring unit){
        const int value=data.value(field,-1);
        group(label);
        auto& r=choices();
        for(int v:values)r.choices.push_back({std::to_wstring(v)+unit,[send,prefix,v]{send(prefix+std::to_wstring(v));},v==value});
    };
    auto monitors=[&](const Json& state,std::wstring prefix){
        auto names=state.value("screenNames",Json::array());
        const int selected=state.value("screen",-1);
        if(names.empty())return;
        group(L"显示器");
        auto& r=choices();
        for(size_t i=0;i<=names.size()&&i<=64;++i){
            auto n=std::to_wstring(i);
            r.choices.push_back({i?L"屏幕 "+n+L"  "+Wide(names[i-1].get<std::string>()):L"所有屏幕",
              [send,prefix,n]{send(prefix+L"|screen|"+n);},selected==int(i)});
        }
    };
    if(pane==Pane::Tasks){
        SYSTEMTIME local{};GetLocalTime(&local);
        const lume::calendar::Date today{local.wYear,local.wMonth,local.wDay};
        if(taskDate.year==1)taskDate=today;
        const auto day=taskDate;
        auto& modes=choices();
        int m=0;
        for(auto name:{L"清单",L"月历",L"四象限"}){
            modes.choices.push_back({name,[this,m]{taskMode=m;},taskMode==m});++m;
        }
        const auto snap=todos->Read();
        if(snap.writable)link(L"＋  新建待办",taskMode==1?std::to_wstring(day.month)+L" 月 "+std::to_wstring(day.day)+L" 日":L"与桌面日历、灵动岛同步",
           [this,date=taskMode==1?day:today]{OpenIslandTodoEditor({},date,native.Handle());});
        else rows.emplace_back(R::Info,L"待办当前为只读",L"");
        std::map<lume::calendar::Date,int> counts;
        std::vector<const todo::TaskView*> tasks;
        for(const auto& task:snap.tasks){
            if(task.deletedAt)continue;
            auto when=todo::GroupDay(task,todos->Time());
            if(when&&!task.completed)++counts[*when];
            if(taskMode==1&&(!when||*when!=day))continue;
            tasks.push_back(&task);
        }
        if(taskMode==1){
            auto& nav=choices();
            nav.choices.push_back({L"‹  上个月",[this,day]{
                if(auto d=lume::calendar::AddDays({day.year,day.month,1},-1))taskDate={d->year,d->month,1};}});
            nav.choices.push_back({std::to_wstring(day.year)+L" 年 "+std::to_wstring(day.month)+L" 月  ·  今天",[this,today]{taskDate=today;}});
            nav.choices.push_back({L"下个月  ›",[this,day]{
                if(auto d=lume::calendar::AddDays({day.year,day.month,1},lume::calendar::DaysInMonth(day.year,day.month)))taskDate=*d;}});
            auto& grid=choices();grid.kind=R::Days;
            for(auto name:{L"一",L"二",L"三",L"四",L"五",L"六",L"日"})grid.choices.push_back({name,{}});
            for(auto cell:lume::calendar::MonthGrid(day.year,day.month,today,1)){
                if(!cell.currentMonth){grid.choices.push_back({{}, {}});continue;}
                auto label=std::to_wstring(cell.date.day);
                if(cell.today)label+=L" 今";
                if(counts.count(cell.date))label+=L" •";
                grid.choices.push_back({label,[this,d=cell.date]{taskDate=d;},cell.date==day});
            }
        }
        if(tasks.empty())rows.emplace_back(R::Info,L"没有待办",taskMode==1?L"点选日期后可直接添加任务":L"");
        auto taskRow=[&](const todo::TaskView& t){
            const auto when=todo::GroupDay(t,todos->Time());
            const auto subtitle=when?std::to_wstring(when->year)+L"/"+std::to_wstring(when->month)+L"/"+std::to_wstring(when->day):L"未设置日期";
            link((t.completed?L"✓  ":L"○  ")+Wide(t.title),subtitle,
                [this,id=t.id,day]{OpenIslandTodoEditor(id,day,native.Handle());});
        };
        const wchar_t* quads[]={L"重要且紧急",L"重要不紧急",L"紧急不重要",L"不重要不紧急"};
        for(int i=0;i<(taskMode==2?4:2);++i){
            bool first=true;
            for(const auto* t:tasks){
                if((taskMode==2?t->quadrant-1:int(t->completed))!=i)continue;
                if(first){group(taskMode==2?quads[i]:i?L"已完成":L"待完成");first=false;}
                taskRow(*t);
            }
        }
        return view;
    }
    if(pane==Pane::Pointer){
        group(L"跟随效果");
        const bool cat=CatWindow()!=nullptr;
        if(GetFileAttributesW(catPath)!=INVALID_FILE_ATTRIBUTES)
            rows.emplace_back(R::Switch,L"跟随小猫",L"使用本机 CatCursor 设置",[this,cat]{CatCommand(cat?C::CatOff:C::CatOn);},cat);
        else rows.emplace_back(R::Info,L"跟随小猫",L"本机尚未安装 CatCursor");
        group(L"试用区   ·   鼠标移到此处预览，移出即恢复");
        auto& optionsRow=choices();
        for(const auto& [label,file]:std::initializer_list<std::pair<std::wstring,std::wstring>>{
            {L"默认",L"aero_arrow.cur"},{L"大号",L"aero_arrow_l.cur"},{L"反色",L"arrow_i.cur"},{L"左手",L"arrow_r.cur"}}){
            wchar_t dir[MAX_PATH]{};GetWindowsDirectoryW(dir,MAX_PATH);
            const auto path=std::wstring(dir)+L"\\Cursors\\"+file;
            if(GetFileAttributesW(path.c_str())!=INVALID_FILE_ATTRIBUTES)
                optionsRow.choices.push_back({label,[this,path]{cursorPreview=path;},cursorPreview==path});
        }
        optionsRow.choices.push_back({L"本地…",[this]{
            wchar_t path[4096]{};OPENFILENAMEW f{};f.lStructSize=sizeof(f);f.hwndOwner=native.Handle();
            f.lpstrFile=path;f.nMaxFile=4096;f.lpstrFilter=L"指针文件\0*.cur;*.ani\0\0";f.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR;
            if(GetOpenFileNameW(&f))cursorPreview=path;
        }});
        if(!cursorPreview.empty()){
            rows.emplace_back(R::Action,std::filesystem::path(cursorPreview).filename().wstring(),L"在这里移动指针试用，点按结束预览",[this]{cursorPreview.clear();});
            rows.back().art=cursorPreview;
        }
        group(L"系统指针   ·   仅在确认后应用");
        link(L"指针方案与预览",L"选择系统方案、导入本地光标或使用默认值",[this]{
            ShellExecuteW(native.Handle(),L"open",L"control.exe",L"main.cpl,,1",nullptr,SW_SHOWNORMAL);});
        link(L"大小与颜色",L"Windows 辅助功能",[this]{
            ShellExecuteW(native.Handle(),L"open",L"ms-settings:easeofaccess-mousepointer",nullptr,nullptr,SW_SHOWNORMAL);});
        return view;
    }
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
        const auto& list=playlist.screens[nativeDisplay];
        using Queue=CovePlaylist::List;
        auto change=[this,key=nativeDisplay](std::function<void(Queue&)> edit){
            return [this,key,edit]{
                auto updated=playlist.screens[key];edit(updated);
                if(!playlist.Save(key,std::move(updated)))
                    MessageBoxW(native.Handle(),L"无法保存轮播列表，已保留原来的配置。",L"泊岸桌面",MB_OK|MB_ICONWARNING);
            };
        };
        auto wall=[this,screen,duration=list.fade](A action,std::string id={},bool flag=false){
            return [this,action,id,screen,flag,duration]{
                ui::WallpaperPageCommand cmd;cmd.action=action;cmd.id=id;cmd.display=screen;cmd.flag=flag;cmd.fadeMs=duration;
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
        group(L"本屏轮播   ·   在封面右上角添加或移除");
        auto& mode=choices();
        for(int i=0;i<3;++i)mode.choices.push_back({i==0?L"手动":i==1?L"定时":L"启动时",change([i](Queue& q){q.mode=i;}),list.mode==i});
        if(list.mode==1){
            auto& interval=choices();
            for(int i:{1,5,15,30,60,120}) interval.choices.push_back({std::to_wstring(i)+L" 分钟",change([i](Queue& q){q.minutes=i;}),list.minutes==i});
        }
        auto& fade=choices();
        for(int i:{0,350,750,1500})fade.choices.push_back({i?L"淡化 "+std::to_wstring(i)+L" ms":L"直接切换",
            change([i](Queue& q){q.fade=i;}),list.fade==i});
        rows.emplace_back(R::Switch,L"随机切换",L"关闭后按列表顺序播放",change([](Queue& q){q.shuffle=!q.shuffle;}),list.shuffle);
        if(!list.ids.empty()){
            const auto candidate=list.Next(library,selected);
            if(!candidate.empty())link(L"下一张",L"拖动下方标题排序，点击标题移出列表",wall(A::Apply,candidate));
            else rows.emplace_back(R::Info,L"暂无其他可用壁纸",L"可点按标题移除失效条目");
            auto& strip=choices();
            for(const auto& id:list.ids){
                auto match=std::find_if(library.begin(),library.end(),[&](const Json& item){return item.value("id","")==id;});
                auto name=match==library.end()||match->value("missing",true)?L"文件缺失":Wide(match->value("title",id));
                strip.choices.push_back({name,change([id](Queue& q){q.ids.erase(std::remove(q.ids.begin(),q.ids.end(),id),q.ids.end());}),selected==id});
            }
            strip.reorder=[change](size_t from,size_t to){
                change([from,to](Queue& q){
                    auto& ids=q.ids;if(from>=ids.size()||to>=ids.size())return;
                    const auto key=ids[from];ids.erase(ids.begin()+from);ids.insert(ids.begin()+to,key);
                })();
            };
        }
        group(L"本地图库   ·   点击封面应用");
        auto posters=CovePlaylist::Posters(options.wallpaperOptions.root,library);
        for(const auto& item:library){
            const auto id=item.value("id","");auto name=Wide(item.value("title",""));
            if(item.value("missing",false)||id.empty())continue;
            bool in=std::find(list.ids.begin(),list.ids.end(),id)!=list.ids.end();
            const auto note=id==selected?L"本屏使用中":item.value("kind","")=="video"?L"动态视频":L"图片";
            rows.emplace_back(R::Picture,name,note,wall(A::Apply,id),id==selected,change([id](Queue& q){
                auto pos=std::find(q.ids.begin(),q.ids.end(),id);
                if(pos==q.ids.end())q.ids.push_back(id);else q.ids.erase(pos);
            }));
            rows.back().art=posters[id];rows.back().included=in;
        }
    }else if(pane==Pane::Widgets){
        advanced(M::WidgetGallery,L"款式与套装");
        group(L"桌面上显示的组件   ·   点击齿轮调整款式");
        auto widget=[&](bool on,const wchar_t* name,C yes,C no,M target,std::wstring id){
            rows.emplace_back(R::Switch,name,L"",[this,on,yes,no]{Dispatch(on?no:yes);},on,[this,id]{
                editWidget=editWidget==id?L"":id;
            });
            if(editWidget!=id)return;
            auto& scale=choices();
            for(int v:{65,80,100,120,150,200})scale.choices.push_back({std::to_wstring(v)+L"%",[send,id,v]{
                send(id+(id==L"spectrum"?L"|size|":L"|scale|")+std::to_wstring(v));}});
            if(id!=L"spectrum"){
                auto& mat=choices();
                for(auto entry:std::vector<std::pair<std::wstring,std::wstring>>{{L"liquid-glass",L"液态"},{L"frosted-glass",L"磨砂"},{L"acrylic",L"亚克力"},{L"none",L"透明"}})
                    mat.choices.push_back({entry.second,[send,id,k=entry.first]{send(id+L"|material|"+k);}});
            }
            if(id==L"clock"){
                auto& styles=choices();
                for(auto entry:std::vector<std::pair<std::wstring,std::wstring>>{{L"digitalCard",L"数字卡片"},{L"analogClassic",L"经典表盘"},{L"analogMinimal",L"极简表盘"},{L"cityCard",L"城市"},{L"simple",L"简约"}})
                    styles.choices.push_back({entry.second,[send,k=entry.first]{send(L"clock|style|"+k);}});
            }
            link(L"更多款式与颜色",L"",more(target));
        };
        widget(clock->Snapshot().enabled,L"时间",C::ClockEnable,C::ClockDisable,M::Clock,L"clock");
        widget(calendar->Snapshot().enabled,L"日历",C::CalendarEnable,C::CalendarDisable,M::Calendar,L"calendar");
        widget(read(weather.State()).value("enabled",false),L"天气",C::WeatherEnable,C::WeatherDisable,M::Weather,L"weather");
        widget(read(todayTodo.State()).value("enabled",false),L"待办清单",C::TodayTodoEnable,C::TodayTodoDisable,M::TodayTodo,L"todayTodo");
        widget(read(almanac.State()).value("enabled",false),L"黄历",C::AlmanacEnable,C::AlmanacDisable,M::Almanac,L"almanac");
        widget(read(performance.State()).value("enabled",false),L"系统性能",C::PerformanceEnable,C::PerformanceDisable,M::Performance,L"performance");
        widget(read(spectrum.State()).value("enabled",false),L"声音频谱",C::SpectrumEnable,C::SpectrumDisable,M::Spectrum,L"spectrum");
        widget(read(pomodoro.State()).value("enabled",false),L"番茄钟",C::PomodoroEnable,C::PomodoroDisable,M::Pomodoro,L"pomodoro");
        widget(read(countdown.State()).value("enabled",false),L"倒数日",C::CountdownEnable,C::CountdownDisable,M::Countdown,L"countdown");
        widget(read(moments.State()).value("enabled",false),L"时光",C::MomentsEnable,C::MomentsDisable,M::Moments,L"moments");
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
            if(!id.empty())msg[op=="save"?"name":"id"]=id;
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
        link(L"保存当前布局",L"使用当前日期和时间命名",[this,layout,read]{
            SYSTEMTIME t{};GetLocalTime(&t);wchar_t name[48]{};
            swprintf_s(name,L"桌面 %02d%02d-%02d%02d%02d",int(t.wMonth),int(t.wDay),int(t.wHour),int(t.wMinute),int(t.wSecond));
            if(read(layout("save",Utf8(name)).value_or(L"")).value("result","")!="saved")
                MessageBoxW(native.Handle(),L"请检查当前组件、布局数量或重复名称。",L"未能保存布局",MB_ICONINFORMATION);
        });
        link(L"管理自定义布局",L"命名与移除",more(M::WidgetGallery));
    }else if(pane==Pane::Dock){
        advanced(M::Dock);auto j=read(dock.State());warn(j);
        monitors(j,L"dock");
        adjust(L"图标大小",j,"iconScale",L"dock|iconScale|",{60,75,85,100,110,120},L"%");
        adjust(L"图标间距",j,"iconSpacing",L"dock|iconSpacing|",{4,8,10,12,16,20,24},L"");
        adjust(L"动画时长",j,"animationDuration",L"dock|animationDuration|",{150,220,300,400,500,650},L" ms");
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
        monitors(j,L"dynamicIsland");
        group(L"尺寸");
        auto& sizes=choices();
        for(const auto& v:std::vector<std::pair<std::string,std::wstring>>{{"small",L"小巧"},{"standard",L"标准"},{"large",L"宽大"}})
            sizes.choices.push_back({v.second,[send,id=v.first]{send(L"dynamicIsland|size|"+Wide(id));},j.value("size","")==v.first});
        using Element=dynamic_island::ExpandedWidget;
        std::vector<Element> elements;
        if(dynamic_island::DecodeExpandedLayout(j.value("expandedLayout",1u),elements)){
            static const wchar_t* names[]={L"音乐",L"日历天气",L"专注",L"系统",L"待办",L"时钟",L"倒数日"};
            auto commit=[send](const std::vector<Element>& value){
                send(L"dynamicIsland|expandedLayout|"+std::to_wstring(dynamic_island::EncodeExpandedLayout(value)));
            };
            group(L"展开组件   ·   拖动排序，点击移出");
            auto& strip=choices();
            for(size_t i=0;i<elements.size();++i){
                strip.choices.push_back({names[int(elements[i])],[elements,commit,i]{
                    auto v=elements;v.erase(v.begin()+i);commit(v);},true});
            }
            strip.reorder=[elements,commit](size_t from,size_t to){
                auto v=elements;auto e=v.at(from);v.erase(v.begin()+from);v.insert(v.begin()+to,e);commit(v);
            };
            if(elements.size()<5){
                group(L"可添加   ·   最多五个");
                auto& pool=choices();
                for(int i=0;i<7;++i)if(!dynamic_island::HasExpandedWidget(elements,Element(i)))
                    pool.choices.push_back({names[i],[elements,commit,i]{auto v=elements;v.push_back(Element(i));commit(v);}});
            }
        }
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
        adjust(L"图标大小",j,"iconScale",L"organizer|iconScale|",{60,75,85,100,110,120},L"%");
        adjust(L"图标间距",j,"iconSpacing",L"organizer|iconSpacing|",{0,4,8,12,16,20,24},L"");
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
        link(L"关于泊岸桌面",L"1.1.7.35   ·   检查更新",more(M::About));
    }
    return view;
}