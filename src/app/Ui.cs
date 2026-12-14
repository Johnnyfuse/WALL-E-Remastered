using System;
using System.IO;
using System.Text;
using System.Globalization;
using System.Collections.Generic;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Automation;

// Both executables embed the same catalogue. Never write UI preferences to
// the game's registry, graphics profiles, or protected installation folder.
internal static class Ui {
    static readonly string FileName=Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "WALL-E Remastered","ui-language.txt");
    static readonly Dictionary<string,string> en=new Dictionary<string,string>();
    static readonly Dictionary<string,string> resources=new Dictionary<string,string>();
    internal static bool English {get;private set;}

    static Ui(){
        using(var reader=new StreamReader(System.Reflection.Assembly.GetExecutingAssembly().GetManifestResourceStream("language.tsv"),Encoding.UTF8)){
            string line;
            while((line=reader.ReadLine())!=null){
                if(line.Length==0||line[0]=='#')continue;
                var row=line.Split('\t');
                var ru=Decode(row[1]);
                en.Add(ru,Decode(row[2]));
                if(row[0]!="-")resources.Add("Ui."+row[0],ru);
            }
        }
        English=ReadLanguage(FileName);
    }
    static string Decode(string text){return text.Replace(@"\n","\n").Replace(@"\s"," ");}
    internal static bool ReadLanguage(string file){
        try{
            if(File.Exists(file)&&new FileInfo(file).Length<=12){
                string code=File.ReadAllText(file).Trim();
                if(code=="en"||code=="ru")return code=="en";
            }
        }catch(IOException){}catch(UnauthorizedAccessException){}
        return CultureInfo.CurrentUICulture.TwoLetterISOLanguageName!="ru";
    }
    static void Save(bool english){
        Directory.CreateDirectory(Path.GetDirectoryName(FileName));
        string tmp=FileName+"."+Guid.NewGuid().ToString("N")+".tmp";
        try{
            File.WriteAllText(tmp,english?"en":"ru",Encoding.ASCII);
            if(File.Exists(FileName))File.Replace(tmp,FileName,null);
            else File.Move(tmp,FileName);
        }finally{if(File.Exists(tmp))File.Delete(tmp);}
    }
    internal static string En(string original){
        string english;
        return en.TryGetValue(original,out english)?english:original;
    }
    internal static string T(string original){return English?En(original):original;}
    static void Apply(Window window,Button button){
        foreach(var pair in resources)window.Resources[pair.Key]=T(pair.Value);
        button.Content=English?"Русский":"English";
        button.ToolTip=English?"Change the interface language to Russian":"Переключить интерфейс на английский язык";
        AutomationProperties.SetName(button,(string)button.ToolTip);
    }
    internal static void Connect(Window window,Action refresh){
        var button=(Button)window.FindName("UiLanguage");
        Apply(window,button);
        button.Click+=(s,e)=>{
            try{Save(!English);}
            catch(Exception ex){
                MessageBox.Show(window,English?"Could not save the language preference. "+ex.Message:
                    "Не удалось сохранить выбранный язык. "+ex.Message,Mod.Title,MessageBoxButton.OK,MessageBoxImage.Warning);
                return;
            }
            English=!English;
            Apply(window,button);
            refresh();
        };
    }
}
