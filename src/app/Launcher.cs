using System;
using System.IO;
using System.Linq;
using System.Text;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Markup;
using System.Windows.Input;
using System.Windows.Threading;
using System.Windows.Automation;
using System.Diagnostics;
using System.Reflection;
using System.Threading;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Windows.Interop;
using System.Windows.Shell;

[assembly: AssemblyTitle("WALL-E Remastered")]
[assembly: AssemblyDescription("Лаунчер графического мода для WALL-E")]
[assembly: AssemblyProduct("WALL-E Remastered")]
[assembly: AssemblyVersion("0.25.0.0")]
partial class Launcher {
    const string AppName="WALL-E Remastered";
    static readonly string[] keys={"Shadows","Relief","Lamps","Volume","SSR","PBR","Temporal","Bounce","AO","TextureScale"};
    static readonly string[] captions={"Плотность теней","Рельеф текстур","Яркость ламп","Объёмный свет","Отражения (SSR)","Материалы (PBR)"};
    static readonly string[] tips={
      "Плотность динамических теней. В режимах «Полный» и «Свой» доступны карты двух ламп.",
      "Глубина рельефа. POM использует 4 шага в «Балансе» и до 8 в «Полном» и «Своём». При 0 % смещение отключено.",
      "Управляет местными источниками света и их вкладом в дымку.",
      "Рассеяние света в воздухе от солнца и ламп. В положении 0 % расчёт отключён.",
      "Видимые в кадре объекты отражаются на глянцевых поверхностях. 0 % отключает SSR.",
      "Блики от ламп, шероховатость, металл, микротени и свечение. При 0 % используется прежняя модель света.",
      "Сглаживает свет и отражения при движении камеры. Работает с SSGI или SSR.",
      "SSGI переносит цвет соседних поверхностей с учётом преград. Учитываются только видимые объекты.",
      "GTAO затемняет стыки и области под предметами. В «Экономном» используется SSAO.",
      "×1 сохраняет оригинал. ×2–×4 восстанавливают цвет и добавляют фактуру. Максимальный кэш при ×4 — 384 МиБ."
    };
    static readonly string[] profileTips={
      "Уменьшает нагрузку. Отключает SSR, объёмный и глобальный свет.",
      "GTAO, мягкие полутени и отражения без непрямого света.",
      "GTAO высокой точности, глобальный свет SSGI и тени двух ламп при поддержке видеокартой.",
      "Свой профиль сохраняется отдельно. 100 % соответствует полному профилю."
    };
    static readonly int[][] defaults={
      new[]{80,60,75,0,0,0,0,0,1,1},new[]{90,85,90,65,80,75,1,0,1,2},new[]{100,100,100,100,100,100,1,1,1,4}
    };
    readonly string work,settings,runner;
    readonly Window w;
    readonly Slider[] sliders=new Slider[6];
    readonly TextBlock[] numbers=new TextBlock[6];
    readonly CheckBox[] checks=new CheckBox[3];
    readonly RadioButton[] tabs=new RadioButton[4];
    readonly DispatcherTimer saver=new DispatcherTimer { Interval=TimeSpan.FromMilliseconds(230) };
    readonly DispatcherTimer watch=new DispatcherTimer { Interval=TimeSpan.FromMilliseconds(800) };
    int[] custom=(int[])defaults[2].Clone();
    bool vulkan;
    int frameLimit=Mod.DefaultFrameRate;
    void SetupFrameLimit(){
        var list=C<ComboBox>("FrameLimit");
        foreach(int rate in Mod.FrameRates)list.Items.Add(rate==0?"Без лимита":rate+" FPS");
        list.SelectedIndex=Array.IndexOf(Mod.FrameRates,frameLimit);
        list.SelectionChanged+=(s,e)=>{
            if(list.SelectedIndex<0)return;
            frameLimit=Mod.FrameRates[list.SelectedIndex];
            Changed();
        };
    }
    void UpdateBackend(){
        var b=C<Button>("Backend");
        b.Content=vulkan?"Vulkan  ·  тест":"DirectX 9";
        b.Foreground=Brush(vulkan?"#FFCC63":"#8FE4F3");
        b.ToolTip=vulkan?"Включён DXVK. Нажмите для возврата к DirectX 9.":"Нажмите для теста Vulkan через DXVK. Требуется совместимый драйвер.";
    }
    int profile=2,hero=0;
    bool updating,dirty,waiting,recovering,warning,seenGame,closed;
    Process worker;
    public static string Base=AppDomain.CurrentDomain.BaseDirectory;
    T C<T>(string name) where T:class {return (T)w.FindName(name);}
    static SolidColorBrush Brush(string color){return new SolidColorBrush((Color)ColorConverter.ConvertFromString(color));}
    public Launcher(string root,string file) {
        work=root;
        settings=file;
        runner=Path.Combine(work,Mod.LauncherName);
        using(var ui=Assembly.GetExecutingAssembly().GetManifestResourceStream("Main.xaml")){
            w=(Window)XamlReader.Load(ui);
        }
        var edition=Mod.Bound(Mod.Game);
        if(!edition.Steam)C<TextBlock>("Edition").Text=edition.Dvd?"ЗАПУСК С DVD  /  RU":"ПРЯМОЙ ЗАПУСК  /  PC";
        var rect=SystemParameters.WorkArea;
        double scale=Math.Min(1,Math.Min((rect.Width-16)/1060,(rect.Height-16)/680));
        w.Width=1060*scale;w.Height=680*scale;
        C<Grid>("Titlebar").MouseLeftButtonDown+=(s,e)=>{if(e.LeftButton==MouseButtonState.Pressed)w.DragMove();};
        C<Button>("Minimize").Click+=(s,e)=>w.WindowState=WindowState.Minimized;
        C<Button>("Quit").Click+=(s,e)=>w.Close();
        if(!File.Exists(settings))C<TextBlock>("SaveInfo").Text="";
        C<Button>("Play").Click+=(s,e)=>Run(false);
        C<Button>("Recover").Click+=(s,e)=>Run(true);
        C<Button>("Reset").Click+=(s,e)=>{custom=(int[])defaults[2].Clone();Select(2);Changed();};
        w.Closing+=(s,e)=>{if(buildingTextures){e.Cancel=true;return;}if(dirty&&!Save()&&MessageBox.Show(w,"Не удалось сохранить параметры. Закрыть без сохранения?",AppName,MessageBoxButton.YesNo)!=MessageBoxResult.Yes)e.Cancel=true;};
        w.Closed+=(s,e)=>{closed=true;saver.Stop();watch.Stop();};
        w.PreviewKeyDown+=(s,e)=>{if(e.Key==Key.Escape&&!buildingTextures){
            if(C<ComboBox>("LabSize").IsDropDownOpen||C<ComboBox>("FrameLimit").IsDropDownOpen||C<ComboBox>("TextureScale").IsDropDownOpen)return;
            if(OptionsOpen){OptionsBack();e.Handled=true;return;}
            if(DeveloperOpen){if(new[]{"Actor","Health","Laser","Category"}.Any(k=>Field(k).IsDropDownOpen))return;DevToggle();e.Handled=true;}
            else w.Close();
        }};
        MakeRows();
        for(int j=0;j<4;j++){
            int i=j;
            tabs[i]=C<RadioButton>("P"+i);
            tabs[i].Checked+=(s,e)=>{if(!updating){Select(i);Changed();}};
        }
        bool ok=LoadSettings();
        SetupFrameLimit();
        UpdateBackend();
        C<Button>("Backend").Click+=(s,e)=>{vulkan=!vulkan;UpdateBackend();Changed();};
        Select(profile);
        SetupWorkshop();
        DeveloperSetup();
        SetupLab();
        OptionsSetup();
        saver.Tick+=(s,e)=>{saver.Stop();Save();};
        watch.Tick+=(s,e)=>Refresh();
        if(!ok){warning=true;Status("Не удалось прочитать настройки. Выбран полный профиль.",true);}
        Refresh();
        w.Loaded+=(s,e)=>watch.Start();
    }
    void Tooltip(FrameworkElement row,int i){
        row.MouseEnter+=(s,e)=>C<TextBlock>("Hint").Text=tips[i];
        row.MouseLeave+=(s,e)=>C<TextBlock>("Hint").Text=profileTips[profile];
        row.GotKeyboardFocus+=(s,e)=>C<TextBlock>("Hint").Text=tips[i];
        row.LostKeyboardFocus+=(s,e)=>C<TextBlock>("Hint").Text=profileTips[profile];
    }
    void MakeRows(){
        for(int i=0;i<6;i++){
            var grid=new Grid {Background=Brush("#01171F25")};
            grid.ColumnDefinitions.Add(new ColumnDefinition{Width=new GridLength(190)});
            grid.ColumnDefinitions.Add(new ColumnDefinition());
            grid.ColumnDefinitions.Add(new ColumnDefinition{Width=new GridLength(73)});
            var label=new TextBlock {Text=captions[i], FontSize=15,VerticalAlignment=VerticalAlignment.Center};
            var slider=sliders[i]=new Slider();
            AutomationProperties.SetName(slider,captions[i]);Grid.SetColumn(slider,1);
            var number=numbers[i]=new TextBlock {FontFamily=new FontFamily("Consolas"),FontWeight=FontWeights.Bold,FontSize=15,Foreground=Brush("#98E2EF"),VerticalAlignment=VerticalAlignment.Center,HorizontalAlignment=HorizontalAlignment.Right};
            Grid.SetColumn(number,2);grid.Children.Add(label);grid.Children.Add(slider);grid.Children.Add(number);
            C<Panel>("Rows").Children.Add(grid);
            int idx=i;
            slider.ValueChanged+=(s,e)=>{if(!updating)Edit(idx);};
            Tooltip(grid,i);
        }
        var scale=C<ComboBox>("TextureScale");
        scale.ItemsSource=new[]{"×1   Оригинал","×2   Баланс","×3   Высокий","×4   Максимум"};
        scale.SelectionChanged+=(s,e)=>{if(!updating&&scale.SelectedIndex>=0)Edit(9);};
        Tooltip(scale,9);
        for(int i=0;i<3;i++){
            int idx=i+6;
            var box=checks[i]=C<CheckBox>(keys[i+6]);
            box.Checked+=(s,e)=>{if(!updating)Edit(idx);};
            box.Unchecked+=(s,e)=>{if(!updating)Edit(idx);};
            Tooltip(box,idx);
        }
    }
    void Sync(){
        for(int i=0;i<6;i++)numbers[i].Text=sliders[i].Value.ToString("0")+" %";
        checks[0].IsEnabled=sliders[4].Value>0||Values()[7]!=0;
        checks[0].IsChecked=checks[0].IsEnabled&&Values()[6]!=0;
    }
    int[] Values(){return profile==3?custom:defaults[profile];}
    void Select(int i){
        updating=true;profile=i;tabs[i].IsChecked=true;
        var values=Values();
        for(int k=0;k<6;k++)sliders[k].Value=values[k];
        C<ComboBox>("TextureScale").SelectedIndex=values[9]-1;
        for(int k=0;k<3;k++)checks[k].IsChecked=values[6+k]!=0;
        Sync();C<TextBlock>("Hint").Text=profileTips[i];updating=false;
    }
    void Edit(int i){
        updating=true;
        if(profile!=3)custom=(int[])defaults[profile].Clone();
        custom[i]=i==9?C<ComboBox>("TextureScale").SelectedIndex+1:i<6?(int)Math.Round(sliders[i].Value):(checks[i-6].IsChecked==true?1:0);
        profile=3;tabs[3].IsChecked=true;
        Sync();C<TextBlock>("Hint").Text=tips[i];updating=false;Changed();
    }
    void Changed(){dirty=true;warning=false;C<TextBlock>("SaveInfo").Text="Сохранение…";saver.Stop();saver.Start();}
    bool LoadSettings(){
        if(!File.Exists(settings))return true;
        try{
            string section="";
            var data=new Dictionary<string,int>();
            foreach(var line in File.ReadAllLines(settings)){
                if(line.StartsWith("[")){section=line.Trim('[',']');continue;}
                if(section=="Art"){
                    if(line.StartsWith("Image0=")||line.StartsWith("Image1="))RestorePng(line[5]-'0',line.Substring(7));
                    continue;
                }
                var v=line.Split('=');
                if(v.Length!=2)continue;
                int value;
                if(section=="Launcher"&&v[0]=="FrameLimit"&&!int.TryParse(v[1],out value))continue;
                data[section+v[0]]=int.Parse(v[1]);
            }
            int p=data["LauncherProfile"];
            if(p<0||p>3)return false;
            if(!data.ContainsKey("PersonalPBR"))data["PersonalPBR"]=100;
            if(!data.ContainsKey("PersonalTextureScale"))
                data["PersonalTextureScale"]=data.ContainsKey("PersonalHD")&&data["PersonalHD"]==0?1:2;
            int[] next=new int[10];
            for(int i=0;i<10;i++){
                int v=data["Personal"+keys[i]];
                if(v<(i==9?1:0)||v>(i<6?150:i==9?4:1))return false;
                next[i]=v;
            }
            profile=p;ReadWorkshop(data);custom=next;
            int fps;
            if(data.TryGetValue("LauncherFrameLimit",out fps)&&Mod.FrameRates.Contains(fps))frameLimit=fps;
            vulkan=data.ContainsKey("LauncherVulkan")&&data["LauncherVulkan"]==1;
            return true;
        }catch{return false;}
    }
    void WriteSection(StringBuilder sb,string section,int[] values){
        sb.AppendLine("["+section+"]");
        sb.AppendLine("HD="+(values[9]==1?0:1));
        for(int i=0;i<10;i++)sb.AppendLine(keys[i]+"="+(section=="Graphics"&&i==6&&values[4]==0&&values[7]==0?0:values[i]));
    }
    bool Save(){
        var text=new StringBuilder();
        WriteSection(text,"Graphics",Values());WriteSection(text,"Personal",custom);
        text.AppendLine("[Launcher]").AppendLine("Profile="+profile).AppendLine("Vulkan="+(vulkan?1:0));
        text.AppendLine("FrameLimit="+frameLimit);
        WriteWorkshop(text);
        string temp=settings+"."+Guid.NewGuid().ToString("N")+".tmp";
        try{
            File.WriteAllText(temp,text.ToString(),Encoding.ASCII);
            if(File.Exists(settings))File.Replace(temp,settings,null);else File.Move(temp,settings);
            C<TextBlock>("SaveInfo").Text="Сохранено";dirty=false;return true;
        }catch(Exception ex){
            try{File.Delete(temp);}catch{}
            warning=true;C<TextBlock>("SaveInfo").Text="Не сохранено";Status("Не удалось сохранить параметры. "+ex.Message,true);return false;
        }
    }
    void Status(string value,bool alert){
        var t=C<TextBlock>("State");t.Text=value;t.ToolTip=value;
        C<System.Windows.Shapes.Ellipse>("Led").Fill=Brush(alert?"#FFAA44":"#74DEC3");
    }
    static bool GameRunning(){
        var procs=Process.GetProcessesByName("WALL-E");
        foreach(var p in procs)p.Dispose();
        return procs.Length>0;
    }
    bool Pending(){return Directory.Exists(Mod.Active);}
    void Refresh(){
        if(buildingTextures)return;
        bool game=GameRunning();
        bool deps=File.Exists(runner);
        bool ready=deps&&File.Exists(Path.Combine(Mod.Game,"WALL-E.exe"))&&File.Exists(Path.Combine(work,"WalleSoft.dll"))&&File.Exists(Path.Combine(work,"surfaces.bin"));
        bool pending=Pending();
        bool busy=labProcess!=null;
        C<Button>("LabRun").Content=busy?"Остановить":"Тест Vulkan";
        C<Button>("LabRun").IsEnabled=busy||(!waiting&&!game&&!pending&&File.Exists(Path.Combine(work,"VulkanLab.exe")));
        C<ComboBox>("LabSize").IsEnabled=!busy&&!waiting;
        C<Button>("DevSwitch").IsEnabled=!busy;
        C<Button>("Play").IsEnabled=!busy&&!waiting&&!game&&ready&&!pending;
        C<Button>("TextureInstall").IsEnabled=!busy&&!waiting&&!game&&!pending&&ready;
        C<ComboBox>("FrameLimit").IsEnabled=!waiting&&!game&&!pending;
        C<Button>("Backend").IsEnabled=!waiting&&!game&&!pending;
        C<Button>("GameSwitch").IsEnabled=!busy&&!waiting&&!game&&!pending&&!SetupActive();
        C<Button>("DevStart").IsEnabled=current!=null&&C<Button>("Play").IsEnabled;
        C<TextBlock>("DevStartTitle").Text=game?"В ИГРЕ":waiting?"ПОДОЖДИТЕ…":"ЗАПУСТИТЬ УРОВЕНЬ";
        C<Button>("Recover").IsEnabled=!busy&&!waiting&&!game&&deps;
        C<Grid>("Controls").IsEnabled=!waiting;
        C<TextBlock>("PlayTitle").Text=game?"В ИГРЕ":waiting?(recovering?"ВОЗВРАТ…":"ЗАПУСК…"):"ИГРАТЬ";
        if(waiting){
            if(game)seenGame=true;
            Status(recovering?"Восстанавливаем файлы…":game?"Игра запущена. Окно лаунчера можно закрыть.":seenGame?"Возвращаем исходные файлы…":"Проверяем файлы и запускаем игру…",false);
        }else if(!warning){
            if(game)Status("WALL-E уже запущена. Изменения вступят в силу при следующем запуске.",false);
            else if(!ready)Status("Не найдена игра или компоненты мода. Запустите установщик повторно.",true);
            else if(pending)Status("Остались временные файлы. Запустите восстановление.",true);
            else Status("Готово к запуску",false);
        }
    }
    void Run(bool restore,string route=null){
        if(labProcess!=null||waiting||GameRunning())return;
        if(!restore&&!Save())return;
        warning=false;seenGame=false;recovering=restore;waiting=true;Refresh();
        try{
            var psi=new ProcessStartInfo(runner,restore?"--restore":route==null?"--play":"--level "+route){
                UseShellExecute=false,CreateNoWindow=true,WorkingDirectory=work,WindowStyle=ProcessWindowStyle.Hidden};
            worker=Process.Start(psi);
            var process=worker;
            ThreadPool.QueueUserWorkItem(delegate{
                process.WaitForExit();int code=process.ExitCode;process.Dispose();
                if(!closed&&!w.Dispatcher.HasShutdownStarted)w.Dispatcher.BeginInvoke(new Action(()=>Finish(code)));
            });
        }catch(Exception ex){waiting=false;warning=true;Refresh();Status(ex.Message,true);}
    }
    void Finish(int code){
        waiting=false;warning=true;Refresh();
        if(code==0)Status(recovering?"Проверка завершена. Временные файлы убраны.":"Игра закрыта. Исходные файлы восстановлены.",false);
        else{
            string msg="Не удалось завершить запуск. Проверьте исходную игру и журнал сеанса.";
            try{
                string line=File.ReadLines(Path.Combine(Path.GetDirectoryName(settings),"session-status.log")).LastOrDefault(x=>x.Contains("ERROR "));
                if(!String.IsNullOrEmpty(line))msg=line.Substring(line.IndexOf("ERROR ")+6);
            }catch{}
            Status(msg,true);
            MessageBox.Show(w,msg,AppName,MessageBoxButton.OK,MessageBoxImage.Warning);
        }
    }
    [STAThread]
    public static int Main(string[] args){
        try{
            if(args.Length>0)return Mod.Worker(args);
            Directory.CreateDirectory(Path.GetDirectoryName(Mod.Settings));
            var app=new Application();
#if QA
            return Exercise(app,args);
#else
            bool first;
            using(var guard=new Mutex(true,@"Local\WALLE_Remastered_Launcher_012",out first)){
                if(!first){MessageBox.Show("Лаунчер уже открыт.",AppName);return 0;}
                var path=Mod.Root;
                var ui=new Launcher(path,Mod.Settings);
                return app.Run(ui.w);
            }
#endif
        }catch(Exception ex){
#if QA
            Console.Error.WriteLine(ex.ToString());
#else
            MessageBox.Show("Не удалось открыть лаунчер. "+ex.GetBaseException().Message,AppName,MessageBoxButton.OK,MessageBoxImage.Warning);
#endif
            return 1;
        }
    }
}

