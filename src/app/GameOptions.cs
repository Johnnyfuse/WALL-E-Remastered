using System;
using System.Linq;
using System.IO;
using System.Collections.Generic;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Automation;
using System.Windows.Input;
using Microsoft.Win32;

// Enumerate the same adapter ordinals and multisample types as the game.
// Only system D3D9 is loaded, independently of the temporary game module.
sealed class VideoCard {
    public string Name;
    public int Id;
    public List<int> Modes=new List<int>(),Samples=new List<int>{0};
    public int MaxAniso=1;
    [DllImport("d3d9.dll"),DefaultDllImportSearchPaths(DllImportSearchPath.System32)]
    static extern IntPtr Direct3DCreate9(uint version);
    delegate int Count(IntPtr d);
    delegate int Identify(IntPtr d,int card,int flags,IntPtr info);
    delegate int Num(IntPtr d,int card,int fmt);
    delegate int Mode(IntPtr d,int card,int fmt,int i,IntPtr data);
    delegate int Check(IntPtr d,int card,int type,int fmt,int window,int samples,IntPtr levels);
    delegate int Caps(IntPtr d,int card,int type,IntPtr data);
    static T Method<T>(IntPtr d,int slot) where T:class{
        return (T)(object)Marshal.GetDelegateForFunctionPointer(Marshal.ReadIntPtr(Marshal.ReadIntPtr(d),slot*IntPtr.Size),typeof(T));
    }
    public static List<VideoCard> Read(){
        var result=new List<VideoCard>();
        IntPtr d=Direct3DCreate9(32);
        if(d==IntPtr.Zero)return result;
        IntPtr buf=Marshal.AllocHGlobal(2048);
        try{
            var count=Method<Count>(d,4);
            var id=Method<Identify>(d,5);
            var modes=Method<Num>(d,6);
            var mode=Method<Mode>(d,7);
            var check=Method<Check>(d,11);
            var caps=Method<Caps>(d,14);
            for(int i=0;i<count(d);i++){
                if(id(d,i,0,buf)<0)continue;
                var card=new VideoCard{Id=i,Name=Marshal.PtrToStringAnsi(buf+512)};
                if(caps(d,i,1,buf)>=0)card.MaxAniso=Marshal.ReadInt32(buf,104);
                int n=modes(d,i,22);
                for(int j=0;j<n;j++)if(mode(d,i,22,j,buf)>=0){
                    int w=Marshal.ReadInt32(buf),h=Marshal.ReadInt32(buf,4);
                    int v=w|(h<<16);
                    if(w>=640&&h>=480&&!card.Modes.Contains(v))card.Modes.Add(v);
                }
                foreach(int m in new[]{1,2,4,8,16})
                    if(check(d,i,1,22,0,m,IntPtr.Zero)>=0&&check(d,i,1,75,0,m,IntPtr.Zero)>=0)card.Samples.Add(m);
                if(card.Modes.Count>0)result.Add(card);
            }
        }finally{Marshal.FreeHGlobal(buf);Marshal.Release(d);}
        return result;
    }
}
partial class Launcher {
    const string RegistryPath=@"Software\WALL-E";
    static readonly string[] Video={"VideoAdapter","VideoResolution","VideoMultisample","VideoTextureQuality","VideoTextureFiltering","VideoAnisotropic"};
    readonly ComboBox[] video=new ComboBox[6];
    readonly Dictionary<string,int> initial=new Dictionary<string,int>(),draft=new Dictionary<string,int>();
    List<VideoCard> cards;
    bool filling;
    bool OptionsOpen { get{return C<Grid>("OptionsPanel").Visibility==Visibility.Visible;} }
    static string ControlKey(int player,int group,int row,int slot){
        return "Controls0"+player+@"\Control.0"+group+"."+row.ToString("00")+(slot==0?".Primary":".Secondary");
    }
    static string[] Actions(int group){
        if(group==0)return new[]{Ui.T("Влево"),Ui.T("Вправо"),Ui.T("Вперёд"),Ui.T("Назад"),Ui.T("Камера влево"),Ui.T("Камера вправо"),Ui.T("Камера вверх"),Ui.T("Камера вниз"),Ui.T("Пауза"),Ui.T("Задачи"),Ui.T("Действие"),Ui.T("Прыжок"),Ui.T("Сложиться в куб"),Ui.T("Лазер"),Ui.T("Интерфейс"),Ui.T("Вид от первого лица"),Ui.T("Привлечь робота")};
        if(group==1)return new[]{Ui.T("Действие в гонке")};
        return new[]{Ui.T("Вверх"),Ui.T("Вниз"),Ui.T("Вправо"),Ui.T("Влево"),Ui.T("Выбор"),Ui.T("Назад"),Ui.T("Доп. действие")};
    }
    static int? ReadValue(RegistryKey root,string key){
        string[] parts=key.Split('\\');
        if(parts.Length==1)return root.GetValue(key) as int?;
        using(var sub=root.OpenSubKey(parts[0]))return sub==null?null:sub.GetValue(parts[1]) as int?;
    }
    static void SetValue(RegistryKey root,string key,int value){
        string[] parts=key.Split('\\');
        if(parts.Length==1)root.SetValue(key,value,RegistryValueKind.DWord);
        else using(var sub=root.OpenSubKey(parts[0],true))sub.SetValue(parts[1],value,RegistryValueKind.DWord);
    }
    static int CommitOptions(RegistryKey root,Dictionary<string,int> before,Dictionary<string,int> after){
        var changed=before.Keys.Where(k=>before[k]!=after[k]).ToArray();
        foreach(string k in changed)
            if(ReadValue(root,k)!=before[k])throw new IOException(Ui.T("Настройки изменились. Открой раздел заново."));
        var done=new Stack<string>();
        try{
            foreach(string k in changed){SetValue(root,k,after[k]);done.Push(k);}
        }catch{
            foreach(string k in done)SetValue(root,k,before[k]);
            throw;
        }
        return done.Count;
    }
    void OptionsSetup(){
        TextureSetup();
        C<Button>("GameSwitch").Click+=(s,e)=>{if(OptionsOpen)OptionsBack();else ShowOptions();};
        C<Button>("OptionsCancel").Click+=(s,e)=>OptionsBack();
        C<Button>("OptionsApply").Click+=(s,e)=>{
            try{
                if(GameRunning()||Pending()||SetupActive())throw new IOException(Ui.T("Сначала закрой игру и GameSetup."));
                if(video.Any(v=>v.SelectedIndex<0))throw new IOException(Ui.T("Выбери разрешение и сглаживание для этой видеокарты."));
                using(var root=Registry.CurrentUser.OpenSubKey(RegistryPath,true)){
                    if(root==null)throw new IOException(Ui.T("Сначала выполни настройку в GameSetup."));
                    CommitOptions(root,initial,draft);
                }
                OptionsBack();Status(Ui.T("Настройки игры сохранены."),false);
            }catch(Exception ex){Hint(ex.Message);}
        };
        C<Button>("NativeSetup").Click+=(s,e)=>{
            if(MessageBox.Show(w,Ui.T("GameSetup может изменить разрешение даже при выходе без сохранения. Несохранённый выбор в этом разделе будет отменён. Открыть GameSetup?"),Ui.T("Настройки игры"),MessageBoxButton.YesNo,MessageBoxImage.Information)!=MessageBoxResult.Yes)return;
            try{
                if(GameRunning()||Pending()||SetupActive())return;
                using(var p=Process.Start(new ProcessStartInfo(Path.Combine(Mod.Game,"GameSetup.exe")){WorkingDirectory=Mod.Game,UseShellExecute=false})){ }
                OptionsBack();
            }catch(Exception ex){Hint(ex.Message);}
        };
        video[0]=C<ComboBox>("VideoAdapter");
        string[] labels=OptionLabels();
        for(int i=1;i<6;i++){
            var grid=new Grid();
            grid.Children.Add(new TextBlock{Text=labels[i-1],FontSize=15,VerticalAlignment=VerticalAlignment.Center});
            var box=video[i]=new ComboBox{Width=232,HorizontalAlignment=HorizontalAlignment.Right};
            AutomationProperties.SetName(box,labels[i-1]);
            grid.Children.Add(box);C<Panel>("OptionsRows").Children.Add(grid);
        }
        for(int i=0;i<6;i++){
            int k=i;
            video[i].DisplayMemberPath="Value";video[i].SelectedValuePath="Key";
            video[i].SelectionChanged+=(s,e)=>{
                if(filling||video[k].SelectedIndex<0)return;
                draft[Video[k]]=(int)video[k].SelectedValue;
                if(k==0)FillAdapter(false);
                if(k==4)video[5].IsEnabled=draft[Video[k]]==2;
            };
        }
        var player=C<ComboBox>("Player");var ctx=C<ComboBox>("Context");
        player.ItemsSource=new[]{Ui.T("Игрок 1"),Ui.T("Игрок 2")};ctx.ItemsSource=new[]{Ui.T("Общее"),Ui.T("Гонки"),Ui.T("Меню")};
        player.SelectedIndex=ctx.SelectedIndex=0;
        player.SelectionChanged+=(s,e)=>{if(!filling)ShowKeys();};ctx.SelectionChanged+=(s,e)=>{if(!filling)ShowKeys();};
    }
    static bool SetupActive(){
        var ps=Process.GetProcessesByName("GameSetup");
        foreach(var p in ps)p.Dispose();
        return ps.Length!=0;
    }
    sealed class Choice {
        public int Key {get;set;}
        public string Value {get;set;}
        public override string ToString(){return Value;}
    }
    void Choices(int i,IEnumerable<int> values,Func<int,string> label,bool preserve){
        var options=values.Distinct().ToDictionary(k=>k,label);
        int current=draft[Video[i]];
        if(preserve&&!options.ContainsKey(current))options.Add(current,Ui.T("Текущее · ")+label(current));
        video[i].ItemsSource=options.Select(v=>new Choice{Key=v.Key,Value=v.Value}).ToArray();
        video[i].SelectedValue=current;
    }
    void FillAdapter(bool preserve){
        filling=true;
        var card=cards.FirstOrDefault(c=>c.Id==draft[Video[0]]);
        if(card==null){filling=false;return;}
        Choices(1,card.Modes.OrderByDescending(v=>v),v=>(v&65535)+" × "+((uint)v>>16),preserve);
        Choices(2,card.Samples,v=>v==0?Ui.T("Выкл."):v+"×",preserve);
        Choices(5,new[]{1,2,4,8,16}.Where(v=>v<=card.MaxAniso),v=>v+"×",preserve);
        video[5].IsEnabled=draft[Video[4]]==2;
        if(video[5].SelectedIndex<0){video[5].SelectedIndex=0;draft[Video[5]]=1;}
        filling=false;
    }
    string[] OptionLabels(){return new[]{Ui.T("Разрешение"),Ui.T("Сглаживание"),Ui.T("Качество текстур"),Ui.T("Фильтрация"),Ui.T("Анизотропия")};}
    void LocalizeOptions(){
        var names=OptionLabels();
        for(int i=1;i<6;i++){
            var row=(Grid)C<Panel>("OptionsRows").Children[i-1];
            ((TextBlock)row.Children[0]).Text=names[i-1];
            AutomationProperties.SetName(video[i],names[i-1]);
        }
        filling=true;
        try{
            ReplaceChoices(C<ComboBox>("Player"),new[]{Ui.T("Игрок 1"),Ui.T("Игрок 2")});
            ReplaceChoices(C<ComboBox>("Context"),new[]{Ui.T("Общее"),Ui.T("Гонки"),Ui.T("Меню")});
            if(!OptionsOpen)return;
            if(!C<Button>("OptionsApply").IsEnabled){ShowOptions();return;}
            FillChoices();
            ShowKeys();
        }finally{filling=false;}
    }

    void FillChoices(){
        Choices(0,cards.Select(c=>c.Id),n=>cards.First(c=>c.Id==n).Name,true);
        Choices(3,new[]{0,1},n=>n==0?Ui.T("Высокое"):n==1?Ui.T("Низкое"):n.ToString(),true);
        Choices(4,new[]{0,1,2},n=>n==0?Ui.T("Билинейная"):n==1?Ui.T("Трилинейная"):n==2?Ui.T("Анизотропная"):n.ToString(),true);
        FillAdapter(true);
    }
    void ShowOptions(){
        if(GameRunning()||Pending()||waiting||SetupActive())return;
        if(DeveloperOpen)DevToggle();
        C<Grid>("HomePanel").Visibility=Visibility.Collapsed;
        C<Grid>("OptionsPanel").Visibility=Visibility.Visible;
        C<Button>("DevSwitch").IsEnabled=false;
        C<Button>("GameSwitch").Content=Ui.T("‹   Назад к графике");
        C<Button>("NativeSetup").IsEnabled=File.Exists(Path.Combine(Mod.Game,"GameSetup.exe"));
        initial.Clear();draft.Clear();filling=true;
        C<Button>("OptionsApply").IsEnabled=false;
        foreach(var b in video)b.ItemsSource=null;
        C<Panel>("Bindings").Children.Clear();
        try{
            using(var root=Registry.CurrentUser.OpenSubKey(RegistryPath)){
                if(root==null)throw new IOException(Ui.T("Сначала открой GameSetup и сохрани настройки."));
                foreach(var key in Video){
                    var v=ReadValue(root,key);
                    if(!v.HasValue)throw new IOException(Ui.T("Нет настроек видео. Выполни настройку в GameSetup."));
                    initial[key]=v.Value;
                }
                for(int p=0;p<2;p++)for(int g=0;g<3;g++)for(int j=0;j<Actions(g).Length;j++)for(int k=0;k<2;k++){
                    string key=ControlKey(p,g,j,k);
                    var v=ReadValue(root,key);if(v.HasValue)initial[key]=v.Value;
                }
            }
            foreach(var pair in initial)draft.Add(pair.Key,pair.Value);
            cards=VideoCard.Read();
            if(!cards.Any(c=>c.Id==draft[Video[0]]))throw new IOException(Ui.T("Видеокарта недоступна. Выбери её в GameSetup."));
            FillChoices();ShowKeys();
            C<Button>("OptionsApply").IsEnabled=true;
        }catch(Exception ex){Hint(ex.Message);}
        finally{filling=false;}
    }
    void OptionsBack(){
        C<Grid>("OptionsPanel").Visibility=Visibility.Collapsed;
        C<Grid>("HomePanel").Visibility=Visibility.Visible;
        C<Button>("DevSwitch").IsEnabled=true;
        C<Button>("GameSwitch").Content=Ui.T("Настройки игры");
        C<Button>("GameSwitch").Focus();Refresh();
    }
    void Hint(string text){C<TextBlock>("KeysHint").Text=text;}
    // DirectInput scan codes for ordinary keyboard keys. Other devices
    // and special keys remain intact and can be edited in GameSetup.
    static readonly Dictionary<Key,int> Scan=KeyboardMap();
    static Dictionary<Key,int> KeyboardMap(){
        var keys=new Dictionary<Key,int>();
        Action<int,string> row=(start,list)=>{
            foreach(string key in list.Split(' '))keys.Add((Key)Enum.Parse(typeof(Key),key),start++);
        };
        row(2,"D1 D2 D3 D4 D5 D6 D7 D8 D9 D0 OemMinus OemPlus Back Tab Q W E R T Y U I O P OemOpenBrackets OemCloseBrackets Return LeftCtrl A S D F G H J K L OemSemicolon OemQuotes OemTilde LeftShift OemBackslash Z X C V B N M OemComma OemPeriod OemQuestion RightShift Multiply LeftAlt Space");
        row(59,"F1 F2 F3 F4 F5 F6 F7 F8 F9 F10");
        row(71,"NumPad7 NumPad8 NumPad9 Subtract NumPad4 NumPad5 NumPad6 Add NumPad1 NumPad2 NumPad3 NumPad0 Decimal");
        row(87,"F11 F12");row(157,"RightCtrl");row(181,"Divide");
        row(199,"Home Up PageUp");row(203,"Left");row(205,"Right");row(207,"End Down PageDown Insert Delete");
        return keys;
    }
    static string KeyText(int value){
        if(value==65533)return "—";
        if((value&65535)!=65535)return Ui.T("Устройство");
        foreach(var kv in Scan)if(kv.Value==(value>>16))return kv.Key.ToString();
        return Ui.T("Код ")+(value>>16);
    }
    void ShowKeys(){
        int player=C<ComboBox>("Player").SelectedIndex,group=C<ComboBox>("Context").SelectedIndex;
        var rows=C<Panel>("Bindings");rows.Children.Clear();
        C<ScrollViewer>("KeyScroll").ScrollToTop();
        Hint(Ui.T("Нажми на назначение, затем на клавишу. Backspace очистит ячейку. Для мыши и геймпада открой GameSetup."));
        var actions=Actions(group);
        for(int j=0;j<actions.Length;j++){
            var line=new Grid{Height=40,Margin=new Thickness(0,0,3,0)};
            line.Children.Add(new TextBlock{Text=actions[j],FontSize=14,VerticalAlignment=VerticalAlignment.Center});
            for(int k=0;k<2;k++){
                string key=ControlKey(player,group,j,k);
                if(!draft.ContainsKey(key))continue;
                var b=new Button{Content=KeyText(draft[key]),Width=115,FontSize=13,Padding=new Thickness(2),
                    Margin=new Thickness(0,2,k==0?125:0,2),HorizontalAlignment=HorizontalAlignment.Right,
                    BorderBrush=Brush("#374D58"),Background=Brush("#101B21"),Foreground=Brush("#92DDEB")};
                AutomationProperties.SetName(b,actions[j]+(k==0?Ui.T(" основная"):Ui.T(" вторая")));
                bool capture=false;
                b.Click+=(s,e)=>{capture=true;b.Focus();b.Content=Ui.T("Нажми…");};
                b.LostKeyboardFocus+=(s,e)=>{capture=false;if(draft.ContainsKey(key))b.Content=KeyText(draft[key]);};
                b.PreviewKeyDown+=(s,e)=>{
                    if(!capture||e.Key==Key.Escape||e.Key==Key.System)return;
                    e.Handled=true;
                    int scan;
                    if(e.Key!=Key.Back&&!Scan.ContainsKey(e.Key)){Hint(Ui.T("Эту клавишу можно настроить через GameSetup."));return;}
                    scan=e.Key==Key.Back?65533:(Scan[e.Key]<<16)|65535;
                    if(scan!=65533&&draft.Any(p=>p.Key!=key&&p.Key.StartsWith(key.Substring(0,key.LastIndexOf('.',key.LastIndexOf('.')-1)+1))&&p.Value==scan)){
                        Hint(Ui.T("Клавиша уже занята. Сначала освободи её с помощью Backspace."));return;
                    }
                    draft[key]=scan;capture=false;b.Content=KeyText(scan);
                    Hint(Ui.T("Изменения вступят в силу после нажатия «Применить»."));
                };
                line.Children.Add(b);
            }
            rows.Children.Add(line);
        }
    }
}
