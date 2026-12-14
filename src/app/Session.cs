using System;
using System.IO;
using System.Linq;
using System.Diagnostics;
using System.Text;
using System.Threading;
using System.Collections.Generic;
using System.Globalization;
partial class Mod {
    internal static readonly string Root=Path.GetDirectoryName(System.Reflection.Assembly.GetExecutingAssembly().Location),
        Game=Directory.GetParent(Root).FullName, Active=Join(Root,"Session"), Proxy=Join(Game,"d3d9.dll"),
        Profile=Bound(Game).UserFolder,
        Settings=Join(Join(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),Profile),"settings.ini");
    static string InSession(string n){return Join(Active,n);}
    static byte[] Patch(byte[] original,string[] p){
        using(var m=new MemoryStream()){
            foreach(string op in p.Skip(3)){
                if(op[0]=='C'){
                    var t=op.Substring(1).Split(',');
                    m.Write(original,int.Parse(t[0]),int.Parse(t[1]));
                }else{
                    byte[] raw=Convert.FromBase64String(op.Substring(1));m.Write(raw,0,raw.Length);
                }
            }
            byte[] result=m.ToArray();Need(Hash(result)==p[2],Ui.T("Ошибка сборки шейдера ")+p[0]);return result;
        }
    }
    static void Snapshot(string file){
        var settings=new Dictionary<string,string>();
        string section="";
        foreach(string s in File.ReadAllLines(file)){
            if(s.StartsWith("[")){section=s.Trim('[',']');continue;}
            int n=s.IndexOf('=');
            if(n>0)settings[section+s.Substring(0,n)]=s.Substring(n+1);
        }
        var buffer=new StringBuilder();
        Func<string,int,int,int> entry=(key,min,max)=>{
            int v=int.Parse(settings[section+key],CultureInfo.InvariantCulture);
            Need(v>=min&&v<=max,Ui.T("Некорректный параметр ")+key);
            buffer.AppendLine(key+"="+v);return v;
        };
        section="Graphics";buffer.AppendLine("[Graphics]");
        foreach(string s in new[]{"Shadows","Relief","Lamps","Volume","SSR"})entry(s,0,150);
        string profile;
        if(!settings.TryGetValue("LauncherProfile",out profile))profile="1";
        string tier=profile=="0"?"0":profile=="2"||profile=="3"?"2":"1";
        buffer.AppendLine("ShadowTier="+tier);
        buffer.AppendLine("MaterialTier="+tier);
        buffer.AppendLine("AOTier="+tier);
        if(settings.ContainsKey("GraphicsPBR"))entry("PBR",0,150);
        else buffer.AppendLine("PBR="+(settings.ContainsKey("LauncherProfile")&&settings["LauncherProfile"]=="0"?"0":settings.ContainsKey("LauncherProfile")&&settings["LauncherProfile"]=="1"?"75":"100"));
        // Older profiles store only HD. Preserve an explicit custom opt-out.
        int scale=profile=="0"?1:profile=="2"?4:2;
        if(profile=="3"&&settings.ContainsKey("GraphicsHD")&&settings["GraphicsHD"]=="0")scale=1;
        if(settings.ContainsKey("GraphicsTextureScale"))scale=entry("TextureScale",1,4);
        else buffer.AppendLine("TextureScale="+scale);
        buffer.AppendLine("HD="+(scale==1?0:1));
        foreach(string s in new[]{"Temporal","Bounce","AO"})entry(s,0,1);
        section="Workshop";buffer.AppendLine("[Workshop]");
        for(int j=0;j<2;j++){
            if(entry("Decal"+j,0,6)==6){
                var raw=Convert.FromBase64String(settings["ArtImage"+j]);Need(raw.Length==65536,Ui.T("Неверный PNG"));
                Put(InSession("session.ini."+j),raw);
            }
            entry("Size"+j,50,120);entry("Back"+j,0,1);
        }
        Put(InSession("session.ini"),Encoding.ASCII.GetBytes(buffer.ToString()));
    }
    static void Prepare(string config){PrepareGame(config,null);}
    static void PrepareGame(string config,string route){
        Validate(Game,true);
        string module=Join(Root,"WalleSoft.dll");
        Verify(module,RendererHash);VerifyBank(Join(Root,"surfaces.bin"));
        Need(!Directory.Exists(Active),Ui.T("Нажмите «Восстановить файлы»."));
        Directory.CreateDirectory(Active);Plain(Active);
        Put(InSession("owner"),Encoding.ASCII.GetBytes(RendererHash));
        Snapshot(config);
        StageRoute(route);
        var patches=Patches();
        foreach(var p in patches){
            string dst=Join(Shaders(Game),p[0]),copy=InSession(p[0]+".original");
            File.Copy(dst,copy);Verify(copy,p[1]);
            Put(InSession(p[0]+".new"),Patch(File.ReadAllBytes(copy),p));
        }
        File.Copy(module,InSession("temp.dll"));Verify(InSession("temp.dll"),RendererHash);
        Validate(Game,true);
        foreach(var p in patches){
            string dst=Join(Shaders(Game),p[0]);
            File.Replace(InSession(p[0]+".new"),dst,null);
            Verify(dst,p[2]);
        }
        ApplyRoute(route);
        File.Move(InSession("temp.dll"),Proxy);
        Put(InSession("loaded"),new byte[0]);
    }
    static void Restore(){
        if(!Directory.Exists(Active))return;
        Plain(Active);
        if(!Directory.EnumerateFileSystemEntries(Active).Any()){Directory.Delete(Active);return;}
        Need(File.ReadAllText(InSession("owner"))==RendererHash,Ui.T("Неизвестный сеанс восстановления."));
        Need(!Running("WALL-E"),Ui.T("Закройте WALL-E перед восстановлением."));
        if(File.Exists(Proxy)&&!File.Exists(InSession("temp.dll"))){
            // The loaded marker or a full set of local backups must exist.
            bool moved=File.Exists(InSession("loaded"))||Patches().All(p=>File.Exists(InSession(p[0]+".original"))&&!File.Exists(InSession(p[0]+".new")));
            if(moved){
                Verify(Proxy,RendererHash);
                for(int i=0;;i++){try{File.Delete(Proxy);break;}catch(IOException){if(i>=24)throw;Thread.Sleep(250);}}
            }
        }
        foreach(var p in Patches()){
            string dst=Join(Shaders(Game),p[0]),copy=InSession(p[0]+".original");
            if(!File.Exists(copy))continue;
            Plain(dst);Plain(copy);
            if(File.Exists(dst)&&HashFile(dst)==p[1])continue;
            Verify(copy,p[1]);
            if(File.Exists(dst)){Verify(dst,p[2]);File.Replace(copy,dst,null);}
            else File.Move(copy,dst);
            Verify(dst,p[1]);
        }
        RestoreRoute();
        foreach(var p in Patches()){
            File.Delete(InSession(p[0]+".new"));File.Delete(InSession(p[0]+".original"));
        }
        foreach(string n in new[]{"loaded","ready","session.ini","session.ini.0","session.ini.1","temp.dll"})File.Delete(InSession(n));
        Need(Directory.GetFileSystemEntries(Active).Length==1,Ui.T("Посторонние файлы в папке сеанса. Проверьте ")+Active);
        File.Delete(InSession("owner"));Directory.Delete(Active);
    }
    static bool Started(){
        foreach(var p in Process.GetProcessesByName("WALL-E")){
            using(p){try{if(String.Equals(p.MainModule.FileName,Join(Game,"WALL-E.exe"),StringComparison.OrdinalIgnoreCase)&&p.MainWindowHandle!=IntPtr.Zero)return true;}catch{}}
        }
        return false;
    }
    static void Session(bool repair,string token,string file,string route){
        using(var gate=new Mutex(false,@"Local\WALL-E-Remastered-Session-014")){
            bool locked;
            try{locked=gate.WaitOne(0);}catch(AbandonedMutexException){locked=true;}
            Need(locked,Ui.T("Дождитесь завершения другого сеанса."));
            try{
                Validate(Game,false);
                Plain(Root);Plain(Shaders(Game));
                Restore();
                if(repair)return;
                try{
                    Confirm(Game);PrepareGame(file,route);
                    Put(InSession("ready"),Encoding.ASCII.GetBytes(token));
                    var timer=Stopwatch.StartNew();
                    while(!Started()){
                        Need(timer.Elapsed.TotalSeconds<85,Ui.T("Игра не открылась из выбранной папки. Проверьте исходную установку и способ запуска игры."));
                        Thread.Sleep(250);
                    }
                }finally{
                    while(Running("WALL-E"))Thread.Sleep(500);
                    Thread.Sleep(600);
                    while(Running("WALL-E"))Thread.Sleep(500);
                    Restore();
                }
            }finally{gate.ReleaseMutex();}
        }
    }
    internal static ProcessStartInfo StartTarget(string folder){
        if(!Confirm(folder).Steam)return new ProcessStartInfo(Join(folder,"WALL-E.exe")){WorkingDirectory=folder,UseShellExecute=false};
        return new ProcessStartInfo("steam://rungameid/331750"){UseShellExecute=true};
    }
    internal static int Worker(string[] args){
        bool child=args[0]=="--session";
        var folder=Path.GetDirectoryName(Settings);
        string log=Join(folder,"session-status.log");
        try{
            if(child){
                Need((args.Length==4||args.Length==5)&&String.Equals(Path.GetFullPath(args[3]),Settings,StringComparison.OrdinalIgnoreCase),Ui.T("Неверные параметры."));
                Session(args[1]=="restore",args[2],args[3],args.Length==5?args[4]:null);return 0;
            }
            Directory.CreateDirectory(folder);
            bool repair=args[0]=="--restore";
            string route=args[0]=="--level"&&args.Length==2?args[1]:null;
            Need(repair||args[0]=="--play"||route!=null,Ui.T("Неверная команда."));
            if(route!=null)DecodeRoute(route);
            Validate(Game,false);
            if(!repair)Confirm(Game);
            string key=Guid.NewGuid().ToString("N");
            var info=new ProcessStartInfo(Join(Root,LauncherName),"--session "+(repair?"restore ":"play ")+key+" \""+Settings+"\""+(route==null?"":" "+route)){UseShellExecute=true,WorkingDirectory=Root,WindowStyle=ProcessWindowStyle.Hidden};
            if(!Writable(Game)||!Writable(Shaders(Game))||!Writable(Root))info.Verb="runas";
            using(var proc=Process.Start(info)){
                if(!repair)while(!proc.WaitForExit(120)){
                    bool ready=false;
                    try{ready=File.ReadAllText(InSession("ready"))==key;}catch(IOException){}
                    if(ready){
                        using(var gameProcess=Process.Start(StartTarget(Game))){
                            Need(gameProcess!=null||Bound(Game).Steam,Ui.T("Не удалось запустить WALL-E.exe."));
                        }
                        break;
                    }
                }
                proc.WaitForExit();
                if(proc.ExitCode!=0)return proc.ExitCode;
            }
            File.WriteAllText(log,DateTime.Now+"  OK  "+args[0]);return 0;
        }catch(Exception ex){
            try{Directory.CreateDirectory(folder);File.WriteAllText(log,DateTime.Now+"  ERROR "+ex.Message);}catch{}
            return 1;
        }
    }
}


