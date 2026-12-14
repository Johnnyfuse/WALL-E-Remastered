using System;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Markup;
using System.Windows.Media;
using System.Reflection;
using System.Diagnostics;
using System.Threading.Tasks;
using System.Windows.Threading;
using System.Security.Principal;
[assembly: AssemblyTitle("WALL-E Remastered • Setup")]
[assembly: AssemblyProduct("WALL-E Remastered")]
[assembly: AssemblyVersion("0.23.3.0")]
class Setup {
    Window w;
    bool busy,done;
    string game;
    T C<T>(string n) where T:class {return (T)w.FindName(n);}
    TextBox field;
    Button action,remove;
    ProgressBar bar;
    CheckBox shortcut;
    internal Setup(){
        using(var f=Mod.Resource("Setup.xaml"))w=(Window)XamlReader.Load(f);
        Ui.Connect(w,CheckPath);
        var rect=SystemParameters.WorkArea;
        w.Width=Math.Min(700,rect.Width-12);w.Height=Math.Min(520,rect.Height-12);
        field=C<TextBox>("Folder");bar=C<ProgressBar>("Progress");shortcut=C<CheckBox>("Shortcut");
        action=C<Button>("Action");remove=C<Button>("Remove");
        w.Closing+=(s,e)=>{if(busy)e.Cancel=true;};
        C<Button>("Browse").Click+=(s,e)=>{
            using(var dialog=new System.Windows.Forms.FolderBrowserDialog()){
                dialog.Description=Ui.T("Укажите каталог WALL E или папку с WALL-E.exe");dialog.ShowNewFolderButton=false;
                if(Directory.Exists(field.Text))dialog.SelectedPath=field.Text;
                if(dialog.ShowDialog()==System.Windows.Forms.DialogResult.OK)field.Text=dialog.SelectedPath;
            }
        };
        field.TextChanged+=(s,e)=>CheckPath();
        C<Button>("Cancel").Click+=(s,e)=>w.Close();
        action.Click+=(s,e)=>{
            if(done){
                try{string folder=Mod.Join(game,Mod.Folder);Process.Start(new ProcessStartInfo(Mod.Join(folder,Mod.LauncherName)){WorkingDirectory=folder,UseShellExecute=true});w.Close();}
                catch(Exception ex){Status(ex.Message,true);}
            }else Begin(false);
        };
        remove.Click+=(s,e)=>{
            if(MessageBox.Show(w,Ui.T("Удалить мод и его ярлык? Игра, сохранения и личные настройки останутся."),Mod.Title,MessageBoxButton.YesNo,MessageBoxImage.Question,MessageBoxResult.No)==MessageBoxResult.Yes)Begin(true);
        };
        field.Text=Mod.Detect();CheckPath();
    }
    void Status(string text,bool alert=false){
        var block=C<TextBlock>("Status");block.Text=text;block.ToolTip=text;
        block.Foreground=new SolidColorBrush((Color)ColorConverter.ConvertFromString(alert?"#FFBC74":"#94DECF"));
    }
    void CheckPath(){
        if(busy||done)return;
        bool installed=false,found=false;
        try{game=Mod.Normalize(field.Text);installed=Mod.Ours(Mod.Join(game,Mod.Folder));found=true;}
        catch{}
        action.IsEnabled=found;
        remove.Visibility=installed?Visibility.Visible:Visibility.Collapsed;
        action.Content=installed?Ui.T("Переустановить"):Ui.T("Установить");
        if(found){
            try{
                var ed=Mod.Inspect(game);
                Status(ed.Label+"  ·  "+(installed?Ui.T("Мод установлен. Настройки сохранятся."):ed.Other?Ui.T("Проверим совместимость архивов и шейдеров."):Ui.T("После проверки файлов начнётся установка.")),ed.Other);
            }catch(Exception ex){action.IsEnabled=false;Status(ex.GetBaseException().Message,true);}
            return;
        }
        Status(Ui.T("Укажите папку установленной игры через «Обзор»."),true);
    }
    void Enable(bool value){
        field.IsReadOnly=!value;
        foreach(string n in new[]{"UiLanguage","Browse","Shortcut","Remove","Action","Cancel"})C<UIElement>(n).IsEnabled=value;
    }
    void Report(int n,string text){
        w.Dispatcher.BeginInvoke(new Action(()=>{bar.Value=n;Status(text);}));
    }
    static bool Admin(){
        return new WindowsPrincipal(WindowsIdentity.GetCurrent()).IsInRole(WindowsBuiltInRole.Administrator);
    }
    async void Begin(bool uninstall){
        if(busy)return;
        bool link=shortcut.IsChecked==true;
        try{
            game=Mod.Normalize(field.Text);field.Text=game;
            busy=true;Enable(false);bar.Value=1;
            Status(Ui.T("Проверяем папку игры…"));
            var ed=uninstall?null:Mod.Inspect(game);
            string token=uninstall?"remove":ed.Token;
            await Task.Run(()=>Mod.Check(game,uninstall));
            if(!uninstall){
                Status(Ui.T("Проверяем совместимость игровых архивов…"),false);
                await Task.Run(()=>Mod.CheckArchives(game));
                if(ed.Other&&MessageBox.Show(w,Ui.T("Архивы и шейдеры совместимы. Эта версия WALL-E.exe не проверена. Лаунчер будет запускать её напрямую из выбранной папки. Продолжайте, только если доверяете своей копии игры.\n\n")+game+Ui.T("\n\nУстановить мод?"),Mod.Title,MessageBoxButton.YesNo,MessageBoxImage.Question,MessageBoxResult.No)!=MessageBoxResult.Yes){
                    Enable(true);bar.Value=0;Status(Ui.T("Установка отменена. Файлы игры не изменены."),false);return;
                }
            }
            if(!Mod.Writable(game)&&!Admin()){
                bar.IsIndeterminate=true;
                Status(Ui.T("Windows запрашивает доступ к папке игры. Дождитесь окончания операции."));
                var start=new ProcessStartInfo(Assembly.GetExecutingAssembly().Location,(uninstall?"--remove ":"--install ")+"\""+game+"\" "+token){Verb="runas",UseShellExecute=true};
                using(var child=Process.Start(start)){
                    await Task.Run(()=>child.WaitForExit());
                    Mod.Need(child.ExitCode==0,Ui.T("Не удалось завершить операцию. Проверьте разрешения на папку игры."));
                }
            }else await Task.Run(()=>Mod.Install(game,uninstall,Report,token));
            string message=uninstall?Ui.T("Мод удалён. Сохранения и личные настройки оставлены."):Ui.T("Мод установлен. Запускайте игру кнопкой «Играть» в лаунчере.");
            bool warn=false;
            if(link||uninstall){
                try{
                    string desktop=Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory);
                    Mod.Need(Directory.Exists(desktop),Ui.T("Рабочий стол недоступен."));
                    var path=Mod.Link(desktop,game,uninstall);
                    if(!uninstall)message=Ui.T("Ярлык «")+Path.GetFileNameWithoutExtension(path)+Ui.T("» создан на рабочем столе.");
                }catch(Exception ex){warn=true;message=(uninstall?Ui.T("Мод удалён. Проверьте ярлык. "):Ui.T("Мод установлен. Не удалось создать ярлык. "))+ex.Message;}
            }
            bar.Value=100;
            C<TextBlock>("Title").Text=uninstall?Ui.T("Мод удалён"):Ui.T("Установка завершена");
            remove.Visibility=Visibility.Collapsed;
            C<Button>("Cancel").IsEnabled=true;
            done=true;action.Content=Ui.T("Открыть лаунчер");action.IsEnabled=!uninstall;
            if(uninstall)action.Visibility=Visibility.Collapsed;
            Status(message,warn);
        }catch(Exception ex){
            Enable(true);bar.Value=0;Status(ex.GetBaseException().Message,true);
        }finally{busy=false;bar.IsIndeterminate=false;}
    }
    [STAThread]public static int Main(string[] args){
        try{
            if(args.Length==3&&Admin()&&(args[0]=="--remove"||args[0]=="--install")){
                Mod.Install(Mod.Normalize(args[1]),args[0]=="--remove",(n,s)=>{},args[2]);return 0;
            }
            var app=new Application();
            var ui=new Setup();
            return app.Run(ui.w);
        }catch(Exception ex){MessageBox.Show(ex.GetBaseException().Message,Mod.Title,MessageBoxButton.OK,MessageBoxImage.Warning);return 1;}
    }
}
