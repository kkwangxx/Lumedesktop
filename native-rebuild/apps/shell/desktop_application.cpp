#include "apps/shell/desktop_application.h"
#include "apps/shell/desktop_service_lifecycle.h"
#include "platform/windows/text_util.h"
#include "platform/windows/lume_window_ids.h"
#include "platform/windows/ui_stall_trace.h"
#include "apps/shell/calendar_session.h"
#include "platform/windows/music_desktop_controls.h"
#include "platform/windows/calendar/todo_sheet_window.h"
#include "platform/windows/control_center/control_center_window.h"
#include "core/todo/todo_time.h"
#include "apps/shell/performance_session.h"
#include "apps/shell/pomodoro_session.h"
#include "apps/shell/countdown_session.h"
#include "apps/shell/moments_session.h"
#include "apps/shell/balanced_game_policy.h"
#include "apps/shell/spectrum_session.h"
#include "apps/shell/resource_snapshot.h"
#include "apps/shell/almanac_session.h"
#include "apps/shell/today_todo_session.h"
#include "apps/shell/weather_session.h"
#include "platform/windows/weather/weather_view.h"
#include "apps/shell/organizer_session.h"
#include "core/settings/json_settings_codec.h"
#include "core/settings/settings_store.h"
#include "core/application_settings/application_settings.h"
#include "platform/windows/diagnostics/runtime_log.h"
#include "apps/shell/material_capture_permission.h"
#include "apps/shell/material_capture_permission_session.h"
#include "apps/shell/todo_board.h"
#include "apps/shell/glass_settings_session.h"
#include "core/ui/clock_page_state.h"
#include "platform/windows/clock_runtime.h"
#include "platform/windows/local_settings_file_store.h"
#include "platform/windows/webview_page_window.h"
#include "platform/windows/reminder/local_reminder_runtime.h"
#include "platform/windows/shell_activation.h"
#include "platform/windows/widget_ui/desktop_level.h"
#include "platform/windows/widget_ui/windows_theme.h"
#include "platform/windows/widget_ui/LumeWidgetPositionEditor.h"
#include "apps/shell/picker_graphics.h"
#include "apps/shell/widget_instances.h"
#include "apps/shell/clock_session.h"
#include <objbase.h>
#include <array>
#include <filesystem>
#include <deque>
#include <set>
#include <map>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iterator>
#include <optional>
#include <thread>
#include <shellapi.h>
#include <shlobj.h>
#include <utility>
#include <type_traits>

namespace lume::shell {
using namespace platform::windows;
namespace {
using lume::text::Utf8;
using lume::text::Wide;
MinimizeAnimationScope AnimationScope(const DesktopApplicationOptions& options) {
    if(!options.verification)return {};
    auto scope=options.verificationMinimizeScope;
    // An omitted verification fixture must never install desktop-wide hooks.
    if(!scope.threadId){scope.threadId=GetCurrentThreadId();scope.processId=GetCurrentProcessId();}
    return scope;
}
ApplicationSettingsOptions SettingsOptions(const DesktopApplicationOptions& options) {
    auto settings=options.applicationSettings;settings.verification=options.verification;return settings;
}
}
struct DesktopApplication::State {
    void DrainMaterialCapturePermission() {
        const auto result=materialPermission.Drain();
        if(exiting||!result)return;
        if(result->native)DispatchNativeMaterial(*result->native,true);
        else Dispatch(result->command,true,result->target);
    }
    void DispatchNativeMaterial(NativeMaterialRequest request,bool permissionChecked=false){
        if(exiting)return;
        if(!permissionChecked&&materialPermission.Defer(request,thread,options.verification))return;
        if(request.target==NativeMaterialTarget::MusicDesktop){
            if(const auto message=musicDesktop.HandleMaterialSelection(request))Post(*message);
            // An added music widget answers for its own window; the page shows the first only.
            else for(auto& extra:musicDesktopExtras)if(extra&&extra->HandleMaterialSelection(request))break;
        }
        Wake();
    }
    // Both desktop entry points use the same editor and TodoSession.
    void OpenTodoEditor(const std::string& id,calendar::Date day,HWND sourceWindow=nullptr){
        if(exiting||!todos)return;
        if(todoEditor.IsOpen()){SetForegroundWindow(todoEditor.Handle());return;}
        const auto snapshot=todos->Read();
        if(!snapshot.writable)return;
        const auto& time=todos->Time();const auto now=WindowsLocalTime::NowMillis();
        todo::Command seed;seed.scope=snapshot.scope;std::optional<todo::TaskView> existing;
        if(!id.empty()){
            const auto found=std::find_if(snapshot.tasks.begin(),snapshot.tasks.end(),[&](const auto& t){return t.id==id&&!t.deletedAt;});
            if(found==snapshot.tasks.end())return;
            existing=*found;seed.id=found->id;seed.type=todo::CommandType::Update;
        } else {
            seed.patch.schedule=todo::DefaultSchedule(day,now,time);
            if(!seed.patch.schedule)return;
        }
        OpenTodoSheet(std::move(seed),std::move(existing),now,sourceWindow,TodoSheetWindow::Mode::Task,
            [this](const todo::Command& command){
                todo::CommandResult result;result.error=todo::Error::ReadOnly;
                if(exiting||!todos)return result;
                return todos->Dispatch(command);
            });
    }
    void OpenTodoSheet(todo::Command seed,std::optional<todo::TaskView> existing,todo::Millis now,
                         HWND sourceWindow,TodoSheetWindow::Mode mode,TodoSheetWindow::Save save,
                         std::optional<TodoSheetWindow::CountdownAppearance> countdownAppearance={}){
        HWND owner=sourceWindow;
        if(!owner&&mode==TodoSheetWindow::Mode::Task)owner=window.Handle();
        RECT anchor{};
        if(!IsWindow(owner)||!GetWindowRect(owner,&anchor))return;
        const unsigned dpi=GetDpiForWindow(owner);
        calendar::Preferences appearance;appearance.ActiveAppearance().material=calendar::Material::FrostedGlass;
        todoEditor.Open(instance,owner,anchor,dpi,appearance,todos->Time(),
            std::move(seed),now,std::move(existing),std::move(save),{},WindowsLocalTime::NowMillis,mode,countdownAppearance);
    }
    void OpenCountdownWidgetEditor(HWND owner,const countdown::Event& current,std::function<bool(std::string,int)> save){
        if(exiting||!todos)return;
        if(todoEditor.IsOpen()){SetForegroundWindow(todoEditor.Handle());return;}
        const auto& time=todos->Time();const auto now=WindowsLocalTime::NowMillis();
        const auto localNow=time.ToLocal(now);
        const auto date=current.date>0?calendar::AddDays({1970,1,1},current.date):
            (localNow?std::optional<calendar::Date>{localNow->date}:std::nullopt);
        if(!date)return;
        const auto schedule=todo::DefaultSchedule(*date,now,time);if(!schedule)return;
        todo::TaskView existing;existing.id="lume-countdown-widget";existing.title=current.title;existing.schedule=*schedule;existing.day=*date;
        todo::Command seed;seed.type=todo::CommandType::Update;seed.id=existing.id;
        OpenTodoSheet(std::move(seed),std::move(existing),now,owner,TodoSheetWindow::Mode::Countdown,
            [this,date,title=current.title,save=std::move(save)](const todo::Command& command){
                todo::CommandResult result;
                result.error=todo::Error::WriteFailed;
                if(exiting||command.type!=todo::CommandType::Update)return result;
                auto text=command.patch.title?*command.patch.title:title;
                // The widget keeps a short title: cut at a character boundary.
                if(text.size()>countdown::kTitleLimit){
                    std::size_t end=countdown::kTitleLimit;
                    while(end>0&&(static_cast<unsigned char>(text[end])&0xc0)==0x80)--end;
                    text.resize(end);
                }
                auto target=*date;
                if(command.patch.schedule){
                    const auto local=todos->Time().ToLocal(command.patch.schedule->startAt);
                    if(!local){result.error=todo::Error::InvalidTime;return result;}
                    target=local->date;
                }
                const int days=calendar::DaysSinceUnixEpoch(target);
                if(days<=0){result.error=todo::Error::InvalidTime;return result;}
                if(save(std::move(text),days)){result.ok=result.committed=result.changed=true;result.error=todo::Error::None;}
                return result;
            });
    }
    // Music from another player, for its minimized window in the Dock.
    std::optional<NowPlaying> NowPlayingCover() {
        const auto media=systemMedia.Snapshot();
        if(!media||media->app.empty()||media->artwork.empty())return std::nullopt;
        if(media->artwork!=dockCoverKey){dockCoverKey=media->artwork;dockCover=platform::windows::DecodeMediaArtwork(dockCoverKey);}
        if(!dockCover)return std::nullopt;
        return NowPlaying{media->app,dockCover};
    }
    std::optional<dynamic_island::Media> RequestExternalPlaying(
        const dynamic_island::Media& media, bool playing) {
        if(exiting||!media.available)return std::nullopt;
        auto updated=systemMedia.SetPlaying(media.session,media.id,playing);
        if(!updated)return std::nullopt;
        FeedMusicWidgets(music::MusicSnapshot{});
        Wake();
        return updated;
    }
    void CalendarWeatherChanged() {
        bool active=false;
        calendar.ForEach([&](CalendarSession& session){active=active||session.WeatherRequested();});
        calendarWeatherConsumer=active;SyncWeatherConsumers();if(active)RefreshCalendarWeather();
    }
    void SyncWeatherConsumers() {
        if(!exiting)weather->SetSharedConsumer(calendarWeatherConsumer);
    }
    void RefreshCalendarWeather() {
        if(exiting||!calendarWeatherConsumer)return;
        const auto reading=weather->Reading();
        platform::windows::CalendarWeather value;
        value.failed=reading.error!=weather::ProviderError::None;
        if(reading.snapshot) {
            const auto& current=*reading.snapshot;
            value.available=true;
            value.isDay=current.isDay;
            value.temperature=static_cast<int>(std::floor(current.temperature+.5));
            value.code=current.weatherCode;
            value.condition=WeatherText(current.condition);
            if(!current.forecast.empty()) {
                value.hasRange=true;
                value.low=static_cast<int>(std::floor(current.forecast.front().low+.5));
                value.high=static_cast<int>(std::floor(current.forecast.front().high+.5));
            }
        }
        calendar.ForEach([&](CalendarSession& session){session.SetWeather(value);});
    }
    State(HINSTANCE instance,DesktopApplicationOptions options):instance(instance),options(std::move(options)),
        preferences(store.Load(this->options.clockPreferencesPath)),
        clock(this->options.clockPreferencesPath,ui::PageCommand::ClockInstanceFirst,ui::PageCommand::ClockEnable,
            [this](const std::wstring& message,bool attention){
                if(exiting)return;
                Post(message);if(attention)Open(ManagerPage::Clock);Wake();},
            [this,instance](std::string path,ClockSession::Notify notify){
                const auto open=[this,file=path]{if(!exiting){clock.Show(file);Open(ManagerPage::Clock);}};
                // The first time widget lives in the application's settings
                // file; an added one keeps a settings file of its own.
                if(path==this->options.clockPreferencesPath)
                    return std::make_unique<ClockSession>(instance,preferences.clock,[this](const settings::ClockSettings& value){
                        auto next=preferences;next.clock=value;
                        if(!store.Save(this->options.clockPreferencesPath,next))return false;
                        preferences=std::move(next);return true;
                    },std::move(notify),open);
                auto own=std::make_shared<settings::SettingsSnapshot>(store.Load(path));
                return std::make_unique<ClockSession>(instance,own->clock,[this,path,own](const settings::ClockSettings& value){
                    auto next=*own;next.clock=value;
                    if(!store.Save(path,next))return false;
                    *own=std::move(next);return true;
                },std::move(notify),open);},
            [](const ClockSession& session){return session.Snapshot().enabled;}),todos(std::make_shared<TodoSession>(this->options.calendarPreferencesPath)),
        calendar(this->options.calendarPreferencesPath,ui::PageCommand::CalendarInstanceFirst,ui::PageCommand::CalendarEnable,
            [this](const std::wstring& message,bool attention){Post(message);if(remindersStarted)reminders.UpdateAppearance(Appearance());if(attention)Open(ManagerPage::Calendar);Wake();},
            [this,instance](std::string path,CalendarSession::Notify notify){
                auto open=[this,file=path]{calendar.Show(file);Open(ManagerPage::Calendar);};
                auto session=std::make_unique<CalendarSession>(instance,std::move(path),std::move(notify),std::move(open),todos);
                // Any calendar on 样式四 keeps the shared weather reading alive.
                session->SetWeatherConsumer([this](bool){CalendarWeatherChanged();});
                return session;},
            [](const CalendarSession& session){return session.Snapshot().enabled;}),
        todayTodo(instance,this->options.todayTodoPreferencesPath,
            Notifier(),
            [this]{Open(ManagerPage::TodayTodo);},todos->Port(),nullptr,
            [this](const std::string& id,calendar::Date day,HWND owner){OpenTodoEditor(id,day,owner);}),
        performance(this->options.performancePreferencesPath,ui::PageCommand::PerformanceInstanceFirst,ui::PageCommand::PerformanceEnable,
            Notifier(ManagerPage::Performance),
            [this,instance](std::string path,PerformanceSession::Notify notify){
                // 打开设置 on a widget shows that widget's settings.
                auto open=[this,file=path]{performance.Show(file);Open(ManagerPage::Performance);};
                return std::make_unique<PerformanceSession>(instance,std::move(path),std::move(notify),std::move(open));},
            [](const PerformanceSession& session){return session.Snapshot().enabled;}),
        pomodoro(this->options.pomodoroPreferencesPath,ui::PageCommand::PomodoroInstanceFirst,ui::PageCommand::PomodoroEnable,
            Notifier(ManagerPage::Pomodoro),
            [this,instance](std::string path,PomodoroSession::Notify notify){
                auto open=[this,file=path]{pomodoro.Show(file);Open(ManagerPage::Pomodoro);};
                auto session=std::make_unique<PomodoroSession>(instance,std::move(path),std::move(notify),std::move(open));
                return session;
            },
            [](const PomodoroSession& session){return session.Snapshot().enabled;}),
        countdown(this->options.countdownPreferencesPath,ui::PageCommand::CountdownInstanceFirst,ui::PageCommand::CountdownEnable,
            Notifier(ManagerPage::Countdown),
            [this,instance](std::string path,CountdownSession::Notify notify){
                auto open=[this,file=path]{countdown.Show(file);Open(ManagerPage::Countdown);};
                auto session=std::make_unique<CountdownSession>(instance,std::move(path),std::move(notify),std::move(open));
                session->SetEditor([this](HWND owner,const countdown::Event& current,std::function<bool(std::string,int)> save){
                    OpenCountdownWidgetEditor(owner,current,std::move(save));});
                return session;},
            [](const CountdownSession& session){return session.Snapshot().enabled;}),
        moments(this->options.momentsPreferencesPath,ui::PageCommand::MomentsInstanceFirst,ui::PageCommand::MomentsEnable,
            Notifier(ManagerPage::Moments),
            [this,instance](std::string path,MomentsSession::Notify notify){
                auto open=[this,file=path]{moments.Show(file);Open(ManagerPage::Moments);};
                return std::make_unique<MomentsSession>(instance,std::move(path),std::move(notify),std::move(open));},
            [](const MomentsSession& session){return session.Snapshot().enabled;}),
        spectrum(this->options.spectrumPreferencesPath,ui::PageCommand::SpectrumInstanceFirst,ui::PageCommand::SpectrumEnable,
            Notifier(ManagerPage::Spectrum),
            [this,instance](std::string path,SpectrumSession::Notify notify){
                // 打开设置 on a widget shows that widget's settings.
                auto open=[this,file=path]{spectrum.Show(file);Open(ManagerPage::Spectrum);};
                return std::make_unique<SpectrumSession>(instance,std::move(path),std::move(notify),std::move(open));},
            [](const SpectrumSession& session){return session.Snapshot().window.enabled;}),
        almanac(this->options.almanacPreferencesPath,ui::PageCommand::AlmanacInstanceFirst,ui::PageCommand::AlmanacEnable,
            Notifier(ManagerPage::Almanac),
            [this,instance](std::string path,AlmanacSession::Notify notify){
                // 打开设置 on a widget shows that widget's settings.
                auto open=[this,file=path]{almanac.Show(file);Open(ManagerPage::Almanac);};
                return std::make_unique<AlmanacSession>(instance,std::move(path),std::move(notify),std::move(open));},
            [](const AlmanacSession& session){return session.Snapshot().enabled;}),
        weather(this->options.weatherPreferencesPath,ui::PageCommand::WeatherInstanceFirst,ui::PageCommand::WeatherEnable,
            [this](const std::wstring& message,bool attention){Post(message);if(attention)Open(ManagerPage::Weather);RefreshCalendarWeather();Wake();},
            [this,instance](std::string path,WeatherSession::Notify notify){
                // 打开设置 on a widget shows that widget's settings.
                auto open=[this,file=path]{weather.Show(file);Open(ManagerPage::Weather);};
                return std::make_unique<WeatherSession>(instance,std::move(path),std::move(notify),std::move(open));},
            [](const WeatherSession& session){return session.Snapshot().window.enabled;}),
        organizer(instance,this->options.organizerPreferencesPath,
            Notifier(ManagerPage::Organizer),
            [this]{Open(ManagerPage::Organizer);},nullptr,
            [](HWND owner,const std::wstring& path) {
                if(path.empty() || path.find(L'"')!=std::wstring::npos)return false;
                const std::wstring arguments=L"\""+path+L"\"";
                return reinterpret_cast<INT_PTR>(ShellExecuteW(owner,L"open",L"explorer.exe",
                    arguments.c_str(),nullptr,SW_SHOWNORMAL))>32;
            },{},!this->options.verification),
        dock(instance,[this]{auto value=this->options.dock;value.verification=this->options.verification;
                value.animationScope=AnimationScope(this->options);
                value.managerWindow=[this]{return window.Handle();};
                value.organizerCollections=[this]{
                    std::vector<lume::dock::Collection> result;
                    const auto& organizerState=organizer.Snapshot();
                    for(const auto& collection:organizerState.collections){
                        const bool automatic=collection.desktopRole!=organizer::DesktopRole::None||
                            collection.id==organizerState.newEntries.collection;
                        lume::dock::Collection group{collection.id,collection.title,{}};
                        group.paths.reserve(collection.items.size());
                        for(const auto& item:collection.items)
                            if(!automatic||!item.desktop)group.paths.push_back(item.path);
                        if(!group.paths.empty()||(!automatic&&collection.enabled&&collection.id!=organizer::DefaultCollectionId))
                            result.push_back(std::move(group));
                    }
                    return result;
                };
                value.addOrganizerPaths=[this](auto id,const auto& paths){return organizer.AddPaths(id,paths);};
                value.arrangeOrganizerPaths=[this](auto id,const auto& paths){return organizer.ArrangeCollection(id,paths);};
                value.renameOrganizerCollection=[this](auto id,auto title){return organizer.RenameCollection(id,title);};
                value.removeOrganizerPath=[this](auto id,auto path){return organizer.RemoveCollectionPath(id,path);};
                value.deleteOrganizerCollection=[this](auto id){return organizer.DeleteCollection(id);};
                if(!value.nowPlaying)value.nowPlaying=[this]{return NowPlayingCover();};return value;}(),
            Notifier(ManagerPage::Dock),
            [this]{Open(ManagerPage::Home);},[this]{Open(ManagerPage::Dock);},[this]{return visible;}),
        systemMedia(),
        applicationSettings(instance,SettingsOptions(this->options),
            [this](const std::wstring& message){
                if(!applicationSettings.HasWork()) {
                    const auto settings=applicationSettings.Preferences();
                    window.SetInterfaceScale(settings.interfaceScale);
                    SetGamePreferences(settings);
                }
                Post(message);
                if(!exiting){ApplyAppearance();Wake();}
            }),
        appInstance(instance),
        musicDesktop(instance,DesktopMusicOptions(),
            [this](const ui::MusicPageCommand& command){MusicDesktopCommand(command);},[this]{Open(ManagerPage::MusicDesktop);}),
        reminders(instance,files,todos->BaseDirectory().empty()?std::string{}:todos->BaseDirectory()+"/local/reminder-ledger.json",
            LocalReminderPorts{[this]{return todos->Read();},&todos->Time(),WindowsLocalTime::NowMillis,
                [this]{todos->RefreshTime();},[this](const std::string& id){return !exiting&&calendar->OpenTodo(id);},
                [this]{ReminderStatus();Wake();},
                this->options.verification ? this->options.verificationReminderAllowed : std::function<bool()>{},{},{}}) {
        if(!this->options.verification)
            organizer.SetDesktopSearchOpener([this](HWND anchor, RECT bounds) { if (!exiting) dock.OpenDesktopSearch(anchor, bounds); });
        todos->SetChanged([this]{
            if(exiting)return;
            calendar.ForEach([](CalendarSession& session){session.RefreshTodos();});todayTodo.Refresh();
            if(remindersStarted)reminders.Refresh();
            if(ready&&visible)Post(todoBoard.State());
        });
        window.SetInterfaceScale(applicationSettings.Preferences().interfaceScale);
        window.ConfigureThreadWake(lume::window_ids::ShellWakeMessage,[this]{DrainPendingWork();});
        window.ConfigureApplicationCommands([this](std::wstring_view message){
            if(exiting)return;
            if(const auto command=ui::ParseApplicationSettingsPageJson(message)) {
                if(command->action==ui::ApplicationSettingsAction::PreviewInterfaceScale) {
                    window.SetInterfaceScale(command->scalePercent);
                    return;
                }
                if(const auto reply=applicationSettings.HandlePage(*command,window.Handle()))Post(*reply);
            } else if(const auto rename=ui::ParseOrganizerRenamePageJson(message)) {
                if(const auto reply=organizer.RenameFromPage(*rename)){Post(*reply);Wake();}
            } else if(const auto glassReply=glassSettings.Handle(message))Post(*glassReply);
            else if(const auto boardReply=todoBoard.Handle(message))Post(*boardReply);
            else if(const auto reply=musicDesktop.HandleMessage(std::wstring(message))) {
                if(!reply->empty())Post(*reply);
            }
        });
        const MaterialSelectionHandler selectMaterial=[this](ui::PageCommand command,HWND source){Dispatch(command,false,source);};
        const NativeMaterialSelectionHandler selectNativeMaterial=[this](NativeMaterialRequest request){DispatchNativeMaterial(std::move(request));};
        musicDesktop.SetMaterialSelectionHandler(selectNativeMaterial);
        calendar.SetMaterialSelectionHandler(selectMaterial);
        calendar.SetOwner([this]{return window.Handle();});
        // Each widget has its own glass settings and corner radius; the page
        // edits those of the widget it shows.
        {
            namespace scope=lume::platform::windows::glass_scope;
            const auto reset=[this](uint32_t which){glassSettings.ResetScope(which);glassSettings.Flush();};
            const auto changed=[this]{if(!exiting)Post(glassSettings.State());};
            weather.SetGlassKind(scope::Weather,reset,changed);
            performance.SetGlassKind(scope::Performance,reset,changed);
            almanac.SetGlassKind(scope::Almanac,reset,changed);
            calendar.SetGlassKind(scope::Calendar,reset,changed);
            clock.SetGlassKind(scope::Clock,reset,changed);
            pomodoro.SetGlassKind(scope::Pomodoro,reset,changed);
            countdown.SetGlassKind(scope::Countdown,reset,changed);
            moments.SetGlassKind(scope::Moments,reset,changed);
            todayTodo.SetGlassHandlers([this](uint32_t from,uint32_t to){
                glassSettings.CopyScope(from,to);glassSettings.Flush();
            },changed);
            // An organizer window that gets a scope of its own starts with the
            // organizer's settings, so nothing changes until it is tuned.
            organizer.SetGlassHandlers([this](uint32_t which){glassSettings.CopyScope(scope::Organizer,which);glassSettings.Flush();},changed);
            glassSettings.SetResolver([this](uint32_t kind){
                return kind==scope::Weather?weather.SelectedGlassScope():kind==scope::Performance?performance.SelectedGlassScope():
                    kind==scope::Almanac?almanac.SelectedGlassScope():kind==scope::Calendar?calendar.SelectedGlassScope():
                    kind==scope::Clock?clock.SelectedGlassScope():kind==scope::Pomodoro?pomodoro.SelectedGlassScope():
                    kind==scope::Countdown?countdown.SelectedGlassScope():kind==scope::Moments?moments.SelectedGlassScope():
                    kind==scope::TodayTodo?todayTodo.SelectedGlassScope():kind==scope::Organizer?organizer.SelectedGlassScope():kind;
            });
        }
        clock.SetOwner([this]{return window.Handle();});
        performance.SetMaterialSelectionHandler(selectMaterial);
        pomodoro.SetMaterialSelectionHandler(selectMaterial);
        countdown.SetMaterialSelectionHandler(selectMaterial);
        countdown.SetOwner([this]{return window.Handle();});
        moments.SetMaterialSelectionHandler(selectMaterial);
        moments.SetOwner([this]{return window.Handle();});
        almanac.SetMaterialSelectionHandler(selectMaterial);
        weather.SetMaterialSelectionHandler(selectMaterial);
        todayTodo.SetMaterialSelectionHandler(selectMaterial);
        organizer.SetMaterialSelectionHandler(selectMaterial);
        dock.SetMaterialSelectionHandler(selectMaterial);
        window.ConfigureVisibility([this](bool visible){
            if(!visible)materialPermission.Cancel();
            if(visible && ready && !exiting) {PostCurrentState();}
        });
        ConfigureServiceLifecycle();
    }
    MusicDesktopSessionOptions DesktopMusicOptions() {
        auto value=options.musicDesktop;
        value.verification=options.verification;
        value.notify=[this](const auto& state){if(!exiting)Post(state);};
        value.wake=[this]{Wake();};
        value.create=[this]{CreateMusicDesktop();};
        return value;
    }
    // The session number of another program's music in a music widget; Lume's
    // own sessions count up from one.
    static constexpr std::uint64_t kExternalMusicSession=0xFFFFFFFFFFFFFF00ull;
    bool MusicWidgetOnDesktop()const{
        if(musicDesktop.Enabled())return true;
        for(const auto& extra:musicDesktopExtras)if(extra&&extra->Enabled())return true;
        return false;
    }
    // What another player is playing, as the music widget's snapshot; nothing
    // while Lume has a track of its own or no other player is active.
    std::optional<music::MusicSnapshot> ExternalMusic(const music::MusicSnapshot& own){
        if(own.current||options.verification||!MusicWidgetOnDesktop())return std::nullopt;
        const auto media=systemMedia.Snapshot();
        if(!media||!media->available||media->app.empty()||media->id.empty()||media->id.size()>128)return std::nullopt;
        music::Track track;
        track.id=media->id;track.title=Utf8(media->title);track.artist=Utf8(media->artist);track.artwork=media->artwork;
        track.duration=std::isfinite(media->duration)&&media->duration>0?media->duration:0;
        music::MusicSnapshot shown;
        shown.session=kExternalMusicSession;shown.current=track;shown.queue={track};
        shown.playing=media->playing;shown.status=media->playing?music::PlaybackStatus::Playing:music::PlaybackStatus::Paused;
        shown.position=media->positionKnown&&std::isfinite(media->position)?std::max(0.0,media->position):0;
        return shown;
    }
    void FeedMusicWidgets(const music::MusicSnapshot& own){
        const auto other=ExternalMusic(own);
        const auto& shown=other?*other:own;
        musicDesktop.Update(shown,other.has_value());
        for(auto& extra:musicDesktopExtras)if(extra&&extra->Enabled())extra->Update(shown,other.has_value());
    }
    // Once a second: another player's track, position and state are only
    // learnt by asking. Lume's own playback arrives through DrainPendingWork.
    inline static State* externalMusicOwner=nullptr;
    static void CALLBACK ExternalMusicTick(HWND,UINT,UINT_PTR,DWORD){
        auto* self=externalMusicOwner;
        if(!self||self->exiting||self->appliedGameIdle||!self->MusicWidgetOnDesktop())return;
        self->FeedMusicWidgets({});
    }
    void MusicDesktopCommand(const ui::MusicPageCommand& command){
        if(command.session==kExternalMusicSession){
            if(exiting)return;
            // The widget shows another player: its buttons work that player.
            if(command.action==ui::MusicAction::Toggle){
                const auto media=systemMedia.Snapshot();
                if(!media||!media->available||media->id!=command.id)return;
                RequestExternalPlaying(*media,!media->playing);
            }
            else if(command.action==ui::MusicAction::Previous)systemMedia.Control(dynamic_island::Action::Previous);
            else if(command.action==ui::MusicAction::Next)systemMedia.Control(dynamic_island::Action::Next);
            return;
        }
    }
    // The music widgets added with 新建音乐. Each keeps its own preferences in
    // "<music widget path>.instance-<n>.json"; the page knows the first only.
    std::string MusicDesktopExtraPath(std::size_t index)const{
        return options.musicDesktop.path+".instance-"+std::to_string(index+1)+".json";
    }
    std::unique_ptr<MusicDesktopSession> MakeMusicDesktopExtra(std::size_t index){
        auto value=DesktopMusicOptions();
        value.path=MusicDesktopExtraPath(index);
        value.glassScope=lume::platform::windows::glass_scope::ForInstance(
            lume::platform::windows::glass_scope::Music,static_cast<std::uint32_t>(index+1));
        value.mediaControls=false;
        value.notify={};
        auto session=std::make_unique<MusicDesktopSession>(appInstance,std::move(value),
            [this](const ui::MusicPageCommand& command){MusicDesktopCommand(command);},[this]{Open(ManagerPage::MusicDesktop);});
        session->SetMaterialSelectionHandler([this](NativeMaterialRequest request){DispatchNativeMaterial(std::move(request));});
        return session;
    }
    void RestoreMusicDesktopExtras(){
        if(options.musicDesktop.path.empty())return;
        std::error_code error;
        for(std::size_t index=0;index<musicDesktopExtras.size();++index){
            if(musicDesktopExtras[index]){musicDesktopExtras[index]->Restore();continue;}
            if(!std::filesystem::exists(std::filesystem::u8path(MusicDesktopExtraPath(index)),error))continue;
            auto session=MakeMusicDesktopExtra(index);
            session->Restore();
            // A closed widget's file stays until its slot is reused.
            if(session->Enabled()){
                musicDesktopExtras[index]=std::move(session);
                FeedMusicWidgets(music::MusicSnapshot{});
            }
        }
    }
    void CreateMusicDesktop(){
        if(exiting||options.musicDesktop.path.empty())return;
        for(std::size_t index=0;index<musicDesktopExtras.size();++index){
            if(musicDesktopExtras[index]&&musicDesktopExtras[index]->Enabled())continue;
            // The free slot starts from the defaults: its file goes, with the
            // backup the store would otherwise recover from.
            musicDesktopExtras[index].reset();
            std::error_code error;
            const auto file=std::filesystem::u8path(MusicDesktopExtraPath(index));
            const auto name=file.filename().wstring();
            std::vector<std::filesystem::path> stale;
            for(std::filesystem::directory_iterator entry(file.parent_path(),error),end;!error&&entry!=end;entry.increment(error))
                if(entry->path().filename().wstring().rfind(name,0)==0)stale.push_back(entry->path());
            for(const auto& path:stale)std::filesystem::remove_all(path,error);
            auto session=MakeMusicDesktopExtra(index);
            session->Restore();
            session->HandleMessage(L"{\"version\":1,\"scope\":\"music-desktop\",\"action\":\"setEnabled\",\"value\":true}");
            if(session->Enabled()){
                musicDesktopExtras[index]=std::move(session);
                FeedMusicWidgets(music::MusicSnapshot{});
            }
            Wake();
            return;
        }
    }
    std::function<void(const std::wstring&,bool)> Notifier(std::optional<ManagerPage> page={}){
        return [this,page](const std::wstring& message,bool attention){Post(message);if(attention&&page)Open(*page);Wake();};
    }
    void ApplyAppearance() {
        const auto appearance=applicationSettings.Preferences();
        SetWidgetLightTheme(appearance.uiTheme=="light-blue");
        const bool english=appearance.language=="en";
        TodoSheetWindow::SetEnglish(english);
        ControlCenterWindow::SetEnglish(english);
    }
    void ConfigureServiceLifecycle(){
        const auto start=[](auto& service){return [target=&service]{target->Restore();};};
        const auto stop=[](auto& service){return [target=&service]{
            if constexpr(std::is_same_v<decltype(target->Shutdown()),bool>)return target->Shutdown();
            else {target->Shutdown();return true;}
        };};
        // Registration is startup order. Priorities preserve the production
        // teardown order independently of how features are declared below.
        lifecycle.Add({"clock",290,start(clock),stop(clock),[this]{return clock->Running();}});
        lifecycle.Add({"calendar",280,start(calendar),stop(calendar),[this]{return calendar->Running();}});
        lifecycle.Add({"performance",250,start(performance),stop(performance),[this]{return performance.Handle()!=nullptr;}});
        lifecycle.Add({"spectrum",260,start(spectrum),stop(spectrum),[this]{return spectrum.Handle()!=nullptr;}});
        lifecycle.Add({"pomodoro",262,start(pomodoro),stop(pomodoro),[this]{return pomodoro.Handle()!=nullptr;}});
        lifecycle.Add({"countdown",264,start(countdown),stop(countdown),[this]{return countdown.Handle()!=nullptr;}});
        lifecycle.Add({"moments",266,start(moments),stop(moments),[this]{return moments.Handle()!=nullptr;}});
        lifecycle.Add({"almanac",240,start(almanac),stop(almanac),[this]{return almanac.Handle()!=nullptr;}});
        lifecycle.Add({"today-todo",230,start(todayTodo),stop(todayTodo),[this]{return todayTodo.Handle()!=nullptr;}});
        lifecycle.Add({"weather",220,start(weather),stop(weather),[this]{return weather.Handle()!=nullptr;}});
        lifecycle.Add({"organizer",210,start(organizer),stop(organizer),[this]{return organizer.Handle()!=nullptr;}});
        lifecycle.Add({"dock",40,start(dock),stop(dock),[this]{return dock.Running()||dock.Snapshot().enabled;}});
        lifecycle.Add({"music-desktop",70,[this]{if(!options.musicDesktop.path.empty()){musicDesktop.Restore();RestoreMusicDesktopExtras();}},
            [this]{for(auto& extra:musicDesktopExtras)if(extra)extra->Shutdown();musicDesktop.Shutdown();return true;},[this]{return musicDesktop.Running();}});
        lifecycle.Add({"application-settings",142,start(applicationSettings),stop(applicationSettings),[this]{return applicationSettings.HasWork();}});
        lifecycle.Add({"material-permission",20,{},[this]{materialPermission.Cancel();return true;},{}});
        lifecycle.Add({"settings-flush",144,{},[this]{applicationSettings.FlushPreferences();glassSettings.Flush();return true;},{}});
        lifecycle.Add({"settings-join",160,{},[this]{applicationSettings.JoinShutdown();return true;},{}});
        lifecycle.Add({"reminders",180,{},stop(reminders),[this]{return reminders.HasWork();}});
    }
    ~State(){todos->SetChanged({});lifecycle.Shutdown();}
    ReminderAppearance Appearance()const{
        const auto& p=calendar->Snapshot();ReminderAppearance out;
        const auto color=[](calendar::Rgba value){return RGB((value.rgb>>16)&255,(value.rgb>>8)&255,value.rgb&255);};
        out.foreground=color(p.TextColor());out.accent=color(p.HighlightColor());
        if(calendar.Handle())GetWindowRect(calendar.Handle(),&out.anchor);
        return out;
    }
    void ReminderStatus(){
        if(!ready||exiting)return;
        Post(reminders.Error()==LocalReminderError::None
            ?L"{\"version\":1,\"type\":\"reminder-status\",\"available\":true}"
            :L"{\"version\":1,\"type\":\"reminder-status\",\"available\":false}");
    }
    void Wake(){if(thread)PostThreadMessageW(thread,lume::window_ids::ShellWakeMessage,0,0);}
    void Post(const std::wstring& message){
        window.Post(message);
        const auto observer=options.onMessage;
        if(options.verification&&observer)observer(message);
    }
    void Navigate(){
        if(!ready||!navigation)return;
        const auto page=*navigation;navigation.reset();
        if(page==ManagerPage::Home)return;
        if(page==ManagerPage::MusicDesktop) {
            Post(L"{\"version\":1,\"type\":\"navigate\",\"page\":\"music\",\"section\":\"desktop\"}");return;
        }
        const wchar_t* name=page==ManagerPage::TodayTodo?L"todayTodo":page==ManagerPage::Calendar?L"calendar":page==ManagerPage::Performance?L"performance":page==ManagerPage::Pomodoro?L"pomodoro":page==ManagerPage::Countdown?L"countdown":page==ManagerPage::Moments?L"moments":page==ManagerPage::Spectrum?L"spectrum":page==ManagerPage::Almanac?L"almanac":page==ManagerPage::Weather?L"weather":page==ManagerPage::Organizer?L"organizer":page==ManagerPage::ApplicationSettings?L"applicationSettings":page==ManagerPage::Dock?L"dock":L"clock";
        Post(std::wstring(L"{\"version\":1,\"type\":\"navigate\",\"page\":\"")+name+L"\"}");
    }
    void SetGamePreferences(const application_settings::Preferences& prefs) {
        gamePolicy.Configure(true,prefs.gamePrograms);
        window_layer::Refresh();
    }
    bool ObserveGame(const window_layer::Context& state) {
        if(exiting)return false;
        const bool idle=gamePolicy.Observe(state,GetTickCount64());
        // Keep a manager visible on another screen usable. Only suspend a
        // covered manager, and wake it immediately on Alt+Tab.
        const HWND manager=window.Handle();
        RECT bounds{},front{};
        const bool covered=gamePolicy.InFront() && manager && IsWindowVisible(manager) &&
            GetWindowRect(manager,&bounds) && GetWindowRect(state.foreground,&front) && window_layer::Covers(front,bounds);
        if(desiredGameIdle!=idle || managerCovered!=covered) {
            desiredGameIdle=idle;managerCovered=covered;Wake();
        }
        return idle;
    }
    void DrainPendingWork(){
        if (!exiting && appliedGameIdle!=desiredGameIdle) {
            appliedGameIdle=desiredGameIdle;
            dock.SetGameIdle(appliedGameIdle);
        }
        if (!exiting) window.SetGameCovered(managerCovered);
        DrainMaterialCapturePermission();
        if(!appliedGameIdle)FeedMusicWidgets({});
    }
    void PostCurrentState(){
        if(!ready||exiting)return;
        Post(clock.State());
        Post(calendar.State());
        Post(performance.State());
        Post(spectrum.State());
        Post(pomodoro.State());
        Post(countdown.State());
        Post(moments.State());
        Post(almanac.State());
        Post(todayTodo.State());
        Post(weather.State());
        Post(organizer.State());
        Post(dock.State());
        Post(glassSettings.State());
        Post(applicationSettings.State());
        Post(musicDesktop.State());
        ReminderStatus();
    }
    void Open(ManagerPage page){
        if(exiting)return;
        navigation=page;
        if(visible){window.Present();Navigate();}
        else {opening=true;Wake();}
    }
    void CloseManager(){materialPermission.Cancel();calendar.ForEach([](CalendarSession& session){session.CancelEditor();});window.RequestClose();}
    void Exit(){
        if(exiting)return;
        exiting=true;materialPermission.Cancel();reminders.Shutdown();calendar.ForEach([](CalendarSession& session){session.CancelEditor();});
        // WM_QUIT also unwinds a native editor, which reposts it to the page loop.
        if(window.Handle())window.RequestClose();else {awaitingQuit=true;PostQuitMessage(0);}
        Wake();
    }
    void Tray(TrayAction action){
        switch(action){case TrayAction::Exit:Exit();break;
        case TrayAction::Open:Open(ManagerPage::Home);break;}
    }
    void Dispatch(ui::PageCommand command,bool permissionChecked=false,HWND source=nullptr){
        if(exiting)return;
        if(!permissionChecked&&materialPermission.Defer(command,source?source:window.Handle(),thread,options.verification,source))return;
        if(source&&(command==ui::PageCommand::TodayTodoLiquidGlass||command==ui::PageCommand::TodayTodoFrostedGlass||command==ui::PageCommand::TodayTodoAcrylic||command==ui::PageCommand::TodayTodoSolid||command==ui::PageCommand::TodayTodoMaterialNone)){
            if(const auto message=todayTodo.HandleMaterialSelection(command,source)){Post(*message);Wake();}
            return;
        }
        if(command==ui::PageCommand::Ready){
            ready=true;PostCurrentState();
            if(!exiting)Navigate();
            return;
        }
        if(command==ui::PageCommand::PerformanceResourceSnapshot) {
            Post(resources::EncodeResourceSnapshot(resources::SampleProcessTree(GetCurrentProcessId())));
            return;
        }
        // The time widgets: the selected one answers the page, its pickers open over the manager.
        if(const auto clockMessage=clock.HandlePage(command,source)){Post(*clockMessage);Wake();}
        else if(command==ui::PageCommand::PerformanceColor){performance.Selected().EditColor(window.Handle());Post(performance.State());Wake();}
        else if(command==ui::PageCommand::SpectrumColor){spectrum.Selected().EditColor(window.Handle());Post(spectrum.State());Wake();}
        else if(command==ui::PageCommand::PomodoroColor){pomodoro.Selected().EditColor(window.Handle());Post(pomodoro.State());Wake();}
        else if(const auto pomodoroMessage=pomodoro.HandlePage(command,source)){Post(*pomodoroMessage);Wake();}
        else if(const auto countdownMessage=countdown.HandlePage(command,source)){Post(*countdownMessage);Wake();}
        else if(const auto momentsMessage=moments.HandlePage(command,source)){Post(*momentsMessage);Wake();}
        else if(command==ui::PageCommand::TodayTodoColor){Post(todayTodo.EditColor(window.Handle()));Wake();}
        else if(const auto message=calendar.HandlePage(command,source)){Post(*message);reminders.UpdateAppearance(Appearance());Wake();}
        else if(const auto performanceMessage=performance.HandlePage(command,source)){Post(*performanceMessage);Wake();}
        else if(const auto spectrumMessage=spectrum.HandlePage(command,source)){Post(*spectrumMessage);Wake();}
        else if(const auto todayMessage=todayTodo.HandlePage(command)){Post(*todayMessage);Wake();}
        else if(const auto almanacMessage=almanac.HandlePage(command,source)){Post(*almanacMessage);Wake();}
        else if(const auto weatherMessage=weather.HandlePage(command,source)){Post(*weatherMessage);RefreshCalendarWeather();Wake();}
        else if(const auto organizerMessage=organizer.HandlePage(command)){Post(*organizerMessage);Wake();}
        else if(const auto dockMessage=dock.HandlePage(command)){Post(*dockMessage);Wake();}
    }
    int Run(){
        if(ran)return 1;
        ran=true;thread=GetCurrentThreadId();MSG queue{};PeekMessageW(&queue,nullptr,WM_USER,WM_USER,PM_NOREMOVE);
        externalMusicOwner=this;
        const UINT_PTR externalMusicTimer=options.verification?0:SetTimer(nullptr,0,1000,&ExternalMusicTick);
        struct StopExternalMusic{UINT_PTR timer;~StopExternalMusic(){if(timer)KillTimer(nullptr,timer);externalMusicOwner=nullptr;}} stopExternalMusic{externalMusicTimer};
        const auto initialized=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);if(FAILED(initialized))return 1;
        // Display permissions must be ready before any restored widget can show.
        lume::platform::windows::desktop_level::Watcher desktopLevel;
        if(!options.verification) {
            SetGamePreferences(applicationSettings.Preferences());
            window_layer::balancedPolicy=[this](const auto& context){return ObserveGame(context);};
            // Screen selection overlays can cover a full display. Keep visual
            // suppression disabled while resource balancing still runs.
            desktopLevel.Start(instance, false);
        }
        lume::platform::windows::window_layer::observer=[](HWND window, auto kind, bool hidden){
            DWORD pid=0;const auto& state=lume::platform::windows::window_layer::context;
            GetWindowThreadProcessId(state.foreground,&pid);
            lume::platform::windows::diag::Log("window-policy", "role="+std::to_string(static_cast<int>(kind))+
                (hidden?" suppressed":" restored")+" foregroundPid="+std::to_string(pid)+
                " protectedDisplays="+std::to_string(state.allDisplays?-1:static_cast<int>(state.fullscreen.size()))+
                " topmost="+std::to_string((GetWindowLongPtrW(window,GWL_EXSTYLE)&WS_EX_TOPMOST)!=0)+
                " visible="+std::to_string(IsWindowVisible(window)!=FALSE));
        };
        lifecycle.Restore();
        ApplyAppearance();
        reminders.UpdateAppearance(Appearance());remindersStarted=true;reminders.Start();
        // Restack desktop widgets when Explorer replaces the desktop host after
        // they were shown (late desktop at boot, wallpaper WorkerW, Explorer restart).
        ApplicationTray tray;
        const bool trayAvailable=tray.Create(instance,[this](TrayAction action){Tray(action);});
        // The tray window lives on this UI thread: it answers the hang probe.
        if(trayAvailable&&!options.verification)lume::platform::windows::diag::StartHangWatch(tray.Window());
        int result=0;
        bool showManager=!options.startHidden||opening;
        do {
            if(showManager) {
                opening=false;visible=true;ready=false;dock.Refresh();
                window.SetInterfaceScale(applicationSettings.Preferences().interfaceScale);
                result=window.Run(instance,[this](ui::PageCommand command){Dispatch(command);return std::wstring{};},options.verification,options.readyScript);
                visible=false;ready=false;calendar.ForEach([](CalendarSession& session){session.CancelEditor();});dock.Refresh();
            }
            // WebView Run consumes its own WM_QUIT and releases all COM ownership.
            // Retain this same native composition until its final widget closes.
            // Exit must let GetMessage consume the quit, including a native
            // editor's repost. PostQuitMessage is synthesized only after pending
            // messages, so a filtered PeekMessage is not a reliable drain.
            // Opening and drag summaries share the bounded diagnostic frame log.
            if(const auto directory=lume::platform::windows::diag::Directory();!directory.empty())
                lume::platform::windows::ui_stall::SetLogPath((directory/L"launchpad-frames.log").wstring());
            while((!exiting||awaitingQuit)&&!opening&&(options.startHidden||lifecycle.HasWork())&&trayAvailable){
                MSG message{};const int got=GetMessageW(&message,nullptr,0,0);
                if(got<=0){exiting=true;awaitingQuit=false;break;}
                if(message.message==lume::window_ids::ShellWakeMessage){DrainPendingWork();continue;}
                TranslateMessage(&message);lume::platform::windows::ui_stall::Run(message);
            }
            showManager=opening;
        }while(!exiting&&opening);
        window_layer::balancedPolicy={};
        todos->SetChanged({});
        if(!lifecycle.Shutdown())result=1;
        thread=0;CoUninitialize();return result;
    }
    HINSTANCE instance;
    DesktopApplicationOptions options;
    // Before every session: their windows attach with these settings.
    GlassSettingsSession glassSettings{options.glassSettingsPath};
    LocalSettingsFileStore files;
    settings::JsonSettingsCodec codec;
    settings::SettingsStore store{files,codec};
    settings::SettingsSnapshot preferences;
    WidgetInstances<ClockSession> clock;
    std::shared_ptr<TodoSession> todos;
    WidgetInstances<CalendarSession> calendar;
    TodayTodoSession todayTodo;
    WidgetInstances<PerformanceSession> performance;
    WidgetInstances<PomodoroSession> pomodoro;
    WidgetInstances<CountdownSession> countdown;
    WidgetInstances<MomentsSession> moments;
    WidgetInstances<SpectrumSession> spectrum;
    WidgetInstances<AlmanacSession> almanac;
    WidgetInstances<WeatherSession> weather;
    OrganizerSession organizer;
    DockSession dock;
    platform::windows::SystemMediaSession systemMedia;
    std::string dockCoverKey;
    std::shared_ptr<const platform::windows::WidgetBitmap> dockCover;
    lume::platform::windows::TodoSheetWindow todoEditor;
    // One protocol for every page that shows the shared to-do board.
    TodoBoard todoBoard{todos.get(),[this](const std::string& id,calendar::Date day){OpenTodoEditor(id,day);}};
    ApplicationSettingsSession applicationSettings;
    HINSTANCE appInstance;
    MusicDesktopSession musicDesktop;
    std::array<std::unique_ptr<MusicDesktopSession>,15> musicDesktopExtras;
    LocalReminderRuntime reminders;
    WebViewPageWindow window;
    std::optional<ManagerPage> navigation;
    DWORD thread=0;
    MaterialCapturePermissionSession materialPermission;
    BalancedGamePolicy gamePolicy;
    bool desiredGameIdle=false,appliedGameIdle=false,managerCovered=false;
    bool visible=false,ready=false,opening=false,exiting=false,ran=false,awaitingQuit=false,remindersStarted=false;
    bool calendarWeatherConsumer=false;
    DesktopServiceLifecycle lifecycle;
};
DesktopApplication::DesktopApplication(HINSTANCE instance,DesktopApplicationOptions options):state_(std::make_unique<State>(instance,std::move(options))){}
DesktopApplication::~DesktopApplication()=default;
int DesktopApplication::Run(){return state_->Run();}
void DesktopApplication::Dispatch(ui::PageCommand command){state_->Dispatch(command);}
void DesktopApplication::Open(ManagerPage page){state_->Open(page);}
void DesktopApplication::CloseManager(){state_->CloseManager();}
void DesktopApplication::Exit(){state_->Exit();}
void DesktopApplication::OnTray(TrayAction action){state_->Tray(action);}
bool DesktopApplication::ClockRunning()const{return state_->clock->Running();}
bool DesktopApplication::CalendarRunning()const{return state_->calendar->Running();}
HWND DesktopApplication::CalendarHandle()const{return state_->calendar.Handle();}
HWND DesktopApplication::ManagerHandle()const{return state_->window.Handle();}
bool DesktopApplication::ManagerReady()const{return state_->ready&&state_->window.Handle();}
}
int RunDesktopApplication(HINSTANCE instance){
    const auto launch=lume::platform::windows::CurrentShellLaunch();
    if(launch.kind==lume::platform::windows::ShellLaunchKind::Invalid)return 2;
    HANDLE singleton=CreateMutexW(nullptr,TRUE,L"Local\\LumeDesktopForkShell");
    if(!singleton)return 1;
    if(GetLastError()==ERROR_ALREADY_EXISTS){
        HWND existing=FindWindowW(lume::window_ids::TrayClass,nullptr);
        if(existing&&launch.kind!=lume::platform::windows::ShellLaunchKind::TrayOnly)PostMessageW(existing,lume::window_ids::TrayOpenMessage,0,0);
        CloseHandle(singleton);return 0;
    }
    lume::shell::DesktopApplicationOptions options;
    // Before anything resolves a data path: honour a folder chosen in Settings.
    std::string dataMoveError;
    lume::platform::windows::ApplyPendingDataMove(dataMoveError);
    if(const auto dataRoot=lume::platform::windows::GetUserDataRootPath();!dataRoot.empty())
        lume::platform::windows::diag::Initialize(std::filesystem::u8path(dataRoot)/L"Diagnostics");
    lume::platform::windows::diag::InstallCrashHandler();
    if(!dataMoveError.empty())lume::platform::windows::diag::Log("app","data directory: "+dataMoveError);
    lume::platform::windows::diag::Log("app",std::string("Lume ")+lume::application_settings::CurrentVersion+" started"+
        (launch.kind==lume::platform::windows::ShellLaunchKind::TrayOnly?" at sign-in (tray only)":"")+", pid "+std::to_string(GetCurrentProcessId()));
    options.startHidden=launch.kind==lume::platform::windows::ShellLaunchKind::TrayOnly;
    options.applicationSettings.preferencesPath=lume::platform::windows::GetApplicationSettingsPath();
    // The settings page only displays these; resolved here so the session stays
    // free of platform dependencies.
    options.applicationSettings.dataDirectory=lume::platform::windows::GetUserDataRootPath();
    options.applicationSettings.pendingDataDirectory=lume::platform::windows::PendingDataDirectory();
    options.applicationSettings.dataDirectoryError=dataMoveError;
    options.applicationSettings.setDataDirectory=lume::platform::windows::SetDataDirectoryChoice;
    if(!options.applicationSettings.preferencesPath.empty())
        options.glassSettingsPath=(std::filesystem::u8path(options.applicationSettings.preferencesPath).parent_path()/L"glass-settings.json").u8string();
    options.clockPreferencesPath=lume::platform::windows::GetUiPreferencesPath();
    options.calendarPreferencesPath=lume::platform::windows::GetCalendarPreferencesPath();
    options.performancePreferencesPath=lume::platform::windows::GetPerformancePreferencesPath();
    options.pomodoroPreferencesPath=lume::platform::windows::GetPomodoroPreferencesPath();
    options.countdownPreferencesPath=lume::platform::windows::GetCountdownPreferencesPath();
    options.momentsPreferencesPath=lume::platform::windows::GetMomentsPreferencesPath();
    options.spectrumPreferencesPath=lume::platform::windows::GetSpectrumPreferencesPath();
    options.almanacPreferencesPath=lume::platform::windows::GetAlmanacPreferencesPath();
    options.todayTodoPreferencesPath=lume::platform::windows::GetTodayTodoPreferencesPath();
    options.weatherPreferencesPath=lume::platform::windows::GetWeatherPreferencesPath();
    options.organizerPreferencesPath=lume::platform::windows::GetOrganizerPreferencesPath();
    options.dock.preferencesPath=lume::platform::windows::GetDockPreferencesPath();
    const auto dataRoot=lume::platform::windows::GetUserDataRootPath();
    if(!dataRoot.empty()) {
        const auto directory=std::filesystem::u8path(dataRoot);
        options.musicDesktop.path=(directory/L"music-widget.json").u8string();
    }
    int result=1;
    {lume::shell::DesktopApplication app(instance,std::move(options));result=app.Run();}
    lume::platform::windows::diag::Log("app","exited, code "+std::to_string(result));
    ReleaseMutex(singleton);CloseHandle(singleton);return result;
}
