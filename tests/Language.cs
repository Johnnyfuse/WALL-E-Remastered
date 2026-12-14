// .NET Framework integration test. Arguments: installer and installed launcher.
// No installation, game launch or Apply. Redirect both preferences to a new folder.
using System;
using System.IO;
using System.Linq;
using System.Collections.Generic;
using System.Globalization;
using System.Reflection;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Threading;

class LanguageTest {
    const BindingFlags All=BindingFlags.Public|BindingFlags.NonPublic|BindingFlags.Static|BindingFlags.Instance;
    static void Check(bool ok,string message){if(!ok)throw new Exception(message);}
    static T Get<T>(Window w,string name){return (T)w.FindName(name);}
    static Window Open(object owner){
        var w=(Window)owner.GetType().GetField("w",All).GetValue(owner);
        w.WindowStartupLocation=WindowStartupLocation.Manual;w.Left=-20000;w.Top=-20000;
        w.ShowInTaskbar=false;w.ShowActivated=false;w.Show();Flush();return w;
    }
    static void Flush(){Dispatcher.CurrentDispatcher.Invoke(DispatcherPriority.ApplicationIdle,new Action(()=>{}));}
    static void Click(Window w,string key){
        var b=Get<Button>(w,key);Check(b.IsEnabled,key+" disabled");
        b.RaiseEvent(new RoutedEventArgs(Button.ClickEvent));Flush();
    }
    static bool Read(Type t,string file){
        return (bool)t.GetMethod("ReadLanguage",All).Invoke(null,new object[]{file});
    }
    static void Redirect(Assembly program,string file){
        var t=program.GetType("Ui");
        t.GetField("FileName",All).SetValue(null,file);
        t.GetProperty("English",All).SetValue(null,Read(t,file),null);
    }
    [STAThread] static int Main(string[] args){
        string root=Path.Combine(Path.GetTempPath(),"Walle-ui-"+Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        try{
            var app=new Application{ShutdownMode=ShutdownMode.OnExplicitShutdown};
            string path=Path.Combine(root,"ui-language.txt"),profile=Path.Combine(root,"profile.ini");
            var installer=Assembly.LoadFile(Path.GetFullPath(args[0]));
            var ui=installer.GetType("Ui");
            Thread.CurrentThread.CurrentUICulture=new CultureInfo("en-US");
            Check(Read(ui,path),"English default");
            File.WriteAllText(path,"bad");
            Thread.CurrentThread.CurrentUICulture=new CultureInfo("ru-RU");
            Check(!Read(ui,path),"invalid choice fallback");
            Redirect(installer,path);
            var setup=Open(Activator.CreateInstance(installer.GetType("Setup"),true));
            Get<TextBox>(setup,"Folder").Text=root;
            Get<CheckBox>(setup,"Shortcut").IsChecked=false;
            Click(setup,"UiLanguage");
            Check(Get<TextBlock>(setup,"Title").Text=="Install the mod"&&File.ReadAllText(path)=="en","install language");
            Check(Get<TextBox>(setup,"Folder").Text==root&&Get<CheckBox>(setup,"Shortcut").IsChecked==false,"setup state");
            Check(Get<TextBlock>(setup,"Status").Text.StartsWith("Click Browse"),"folder warning");
            setup.Close();
            var launcher=Assembly.LoadFile(Path.GetFullPath(args[1]));
            Redirect(launcher,path);
            var type=launcher.GetType("Launcher");
            var owner=Activator.CreateInstance(type,All,null,new object[]{Path.GetDirectoryName(launcher.Location),profile},null);
            var w=Open(owner);
            Check(Get<TextBlock>(w,"PlayTitle").Text=="PLAY","installer preference");
            Get<ComboBox>(w,"TextureScale").SelectedIndex=2;
            Get<RadioButton>(w,"Unit1").IsChecked=true;
            Click(w,"Decal2");
            Click(w,"UiLanguage");
            Check(Get<TextBlock>(w,"PlayTitle").Text=="ИГРАТЬ"&&Get<ComboBox>(w,"TextureScale").SelectedIndex==2,"graphics state");
            Check(Get<TextBlock>(w,"StickerName").Text.Contains("Орбита")&&Get<RadioButton>(w,"Unit1").IsChecked==true,"workshop state");
            Click(w,"DevSwitch");
            var search=Get<TextBox>(w,"DevSearch");
            var list=Get<ListBox>(w,"DevList");
            Check(list.Items.Count==37,"route count");
            search.Text="Sandstorm";
            Check(Get<TextBlock>(w,"DevName").Text=="Песчаная буря","English search in Russian");
            Get<ComboBox>(w,"DevHealth").SelectedIndex=6;
            Get<ComboBox>(w,"DevLaser").SelectedIndex=2;
            Get<CheckBox>(w,"DevSkip").IsChecked=true;
            Click(w,"UiLanguage");
            Check(Get<TextBlock>(w,"DevName").Text=="Sandstorm"&&Get<ComboBox>(w,"DevHealth").SelectedIndex==6&&
                Get<ComboBox>(w,"DevLaser").SelectedIndex==2&&Get<CheckBox>(w,"DevSkip").IsChecked==true,"developer settings");
            search.Text="Песчаная буря";Check(list.Items.Count==1,"Russian search in English");
            search.Clear();
            foreach(ListBoxItem item in list.Items){
                Check(!item.ToolTip.ToString().Any(c=>c>=0x400&&c<0x500),"untranslated route");
            }
            Click(w,"GameSwitch");
            if(Get<Button>(w,"OptionsApply").IsEnabled){
                var video=(ComboBox[])type.GetField("video",All).GetValue(owner);
                video[3].SelectedIndex=1;
                Get<ComboBox>(w,"Player").SelectedIndex=1;
                Get<ComboBox>(w,"Context").SelectedIndex=2;
                var draft=(Dictionary<string,int>)type.GetField("draft",All).GetValue(owner);
                var expected=new Dictionary<string,int>(draft);
                Click(w,"UiLanguage");
                Check(expected.Count==draft.Count&&expected.All(kv=>draft[kv.Key]==kv.Value),"options draft");
                Check(video[3].SelectedItem.ToString()=="Низкое"&&Get<ComboBox>(w,"Player").SelectedIndex==1&&
                    Get<ComboBox>(w,"Context").SelectedIndex==2,"options language");
                Console.WriteLine("PASS video and key bindings");
            }else{Console.WriteLine("SKIP original game settings unavailable");Click(w,"UiLanguage");}
            w.Close();
            Check(!Read(ui,path),"launcher preference");
            Console.WriteLine("PASS setup, persistence, graphics, workshop, search and developer settings");return 0;
        }catch(Exception ex){Console.Error.WriteLine(ex.GetBaseException());return 1;}
        finally{
            foreach(var file in new[]{"ui-language.txt","profile.ini"})File.Delete(Path.Combine(root,file));
            Directory.Delete(root);
        }
    }
}
