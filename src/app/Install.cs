using System;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;
using System.Collections.Generic;
using Microsoft.Win32;
using System.Runtime.InteropServices;
partial class Mod {
    internal const string Marker="Steam-331750.014";
    internal static readonly string[] Known={BindingFile,LauncherName,"VulkanLab.exe","VulkanLab-Notices.txt","WalleSoft.dll","surfaces.bin","Textures4.bin","README.md",Marker,"render.log"};
    static string Value(string file,string key){
        if(!File.Exists(file))return null;
        var m=Regex.Match(File.ReadAllText(file),"\""+key+"\"\\s*\"([^\"]+)\"",RegexOptions.IgnoreCase);
        return m.Success?m.Groups[1].Value.Replace(@"\\",@"\"):null;
    }
    internal static string Normalize(string input){
        string path=Path.GetFullPath(input.Trim().Trim('"')).TrimEnd('\\');
        if(File.Exists(path)&&Path.GetFileName(path).Equals("WALL-E.exe",StringComparison.OrdinalIgnoreCase))path=Path.GetDirectoryName(path);
        foreach(var p in new[]{path,Join(path,"WALL-E"),Join(path,@"steamapps\common\WALL E\WALL-E"),Join(path,@"WALL E\WALL-E")}){
            if(File.Exists(Join(p,"WALL-E.exe")))return p;
        }
        throw new IOException("Выберите папку WALL E или папку с WALL-E.exe.");
    }
    internal static string Detect(){
        var roots=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach(string p in new[]{
            Registry.GetValue(@"HKEY_CURRENT_USER\Software\Valve\Steam","SteamPath",null) as string,
            Registry.GetValue(@"HKEY_LOCAL_MACHINE\SOFTWARE\WOW6432Node\Valve\Steam","InstallPath",null) as string,
            Join(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFilesX86),"Steam")
        })if(!String.IsNullOrWhiteSpace(p))roots.Add(p.Replace('/','\\'));
        foreach(var root in roots.ToArray())try{
            var file=Join(root,@"steamapps\libraryfolders.vdf");
            if(File.Exists(file))foreach(Match m in Regex.Matches(File.ReadAllText(file),"\"path\"\\s*\"([^\"]+)\"",RegexOptions.IgnoreCase))
                roots.Add(m.Groups[1].Value.Replace(@"\\",@"\"));
        }catch(IOException){}catch(UnauthorizedAccessException){}
        foreach(var root in roots)try{
            string name=Value(Join(root,@"steamapps\appmanifest_331750.acf"),"installdir");
            if(String.IsNullOrEmpty(name))continue;
            string p=Normalize(Join(root,@"steamapps\common\"+name));
            if(HashFile(Join(p,"WALL-E.exe"))==GameHash)return p;
        }catch{}
        foreach(var root in roots)try{return Normalize(root);}catch{}
        string local=Path.Combine(Path.GetPathRoot(Environment.SystemDirectory),"WALLE");
        if(Directory.Exists(local))try{var result=Normalize(local);Inspect(result);return result;}catch{}
        foreach(var baseDir in new[]{Environment.GetFolderPath(Environment.SpecialFolder.ProgramFilesX86),
                Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles),Path.GetPathRoot(Environment.SystemDirectory)})
            foreach(var rel in new[]{@"Disney Interactive Studios\WALL-E",@"THQ\WALL-E",@"Games\WALL-E","WALL-E","WALL E"})
                try{var path=Normalize(Join(baseDir,rel));Inspect(path);return path;}catch(IOException){}catch(UnauthorizedAccessException){}
        return "";
    }
    internal static bool Ours(string target){
        string id=Join(target,Marker);
        if(!File.Exists(id))return false;
        string version=File.ReadAllText(id).Trim();
        return Regex.IsMatch(version,@"\AWALL-E Remastered \| (331750|DVD-RU|PC) \| 0\.(19\.1|20\.0|21\.0|22\.0|23\.[012]|24\.[01]|25\.0)\z") || version=="WALL-E Remastered | 331750 | 0.14.0" || version=="WALL-E Remastered | 331750 | 0.14.1" || version=="WALL-E Remastered | 331750 | 0.15.0" || version=="WALL-E Remastered | 331750 | 0.16.0" || version=="WALL-E Remastered | 331750 | 0.17.0" || version=="WALL-E Remastered | 331750 | 0.18.0" || version=="WALL-E Remastered | 331750 | 0.19.0" || version=="WALL-E Remastered | DVD-RU | 0.19.0";
    }
    // Only the three unused font slots changed. The header and all
    // drawable texture offsets are identical to the 0.23.0 pack.
    static bool HasPack(string dir){
        string p=Join(dir,"Textures4.bin");
        if(!File.Exists(p))return false;
        Plain(p);
        using(var f=File.OpenRead(p))using(var r=new BinaryReader(f)){
            Need(f.Length==8147917840L&&System.Text.Encoding.ASCII.GetString(r.ReadBytes(14))=="WALLE-RGB4-023",
                "Не удалось распознать Textures4.bin. Сохраните этот файл вне папки мода и повторите попытку.");
        }
        return true;
    }
    internal static void CheckContents(string dir){
        Plain(dir);Need(Ours(dir),"В папке Remastered уже есть другие файлы. Выберите исходную папку игры.");
        Need(!Directory.Exists(Join(dir,"Session")),"Сначала нажмите «Восстановить файлы» в лаунчере и закройте его.");
        foreach(var p in Directory.GetFileSystemEntries(dir)){
            Plain(p);
            Need(File.Exists(p)&&Known.Contains(Path.GetFileName(p),StringComparer.OrdinalIgnoreCase),"В папке мода есть дополнительный файл. Сохраните его отдельно. "+p);
        }
    }
    static void ClearOwned(string path,string game){
        string name=Path.GetFileName(path);
        Need(Path.GetDirectoryName(Path.GetFullPath(path)).Equals(game,StringComparison.OrdinalIgnoreCase)&&
             Regex.IsMatch(name,@"^Remastered\.(new|old)-[0-9a-f]{32}$"),"Недопустимый временный путь.");
        Plain(path);
        foreach(var file in Known.Concat(new[]{"BuildMaps.dll"})){
            string p=Join(path,file);Plain(p);File.Delete(p);
        }
        Directory.Delete(path,false);
    }
    internal static void Check(string game,bool remove){
        string target=Join(game,Folder);
        Need(!Running("WALL-E-Launcher")&&!Running("VulkanLab"),"Закройте тест Vulkan, лаунчер и дождитесь завершения восстановления.");
        Plain(game);Plain(target);
        if(Directory.Exists(target))CheckContents(target);
        else Need(!remove,"Мод в этой папке не найден.");
        if(remove){Need(!Running("WALL-E"),"Закройте игру.");return;}
        Validate(game,true);
        Inspect(game);
        Verify(Join(game,@"DATAS\P_WALLE.DPC"),WallHash);Verify(Join(game,@"DATAS\P_EVE.DPC"),EveHash);
        Need(new DriveInfo(Path.GetPathRoot(game)).AvailableFreeSpace>1550L*1024*1024,"Для установки нужно 1 550 МиБ свободного места.");
    }
    internal static void Install(string game,bool remove,Action<int,string> report,string expected){
        Need(remove || Inspect(game).Token==expected,"Выбранная версия игры изменилась. Откройте установщик ещё раз.");
        string target=Join(game,Folder);
        string temp=target+".new-"+Guid.NewGuid().ToString("N"),previous=target+".old-"+Guid.NewGuid().ToString("N");
        using(var guard=new System.Threading.Mutex(false,@"Local\WALL-E-Remastered-Install-014")){
            bool locked;
            try{locked=guard.WaitOne(0);}catch(System.Threading.AbandonedMutexException){locked=true;}
            Need(locked,"Установка уже выполняется.");
            bool staged=false,backed=false;
            try{
                report(2,"Проверяем версию и файлы игры");
                Check(game,remove);
                if(!remove){
                    var ed=Inspect(game);
                    Need(ed.Token==expected,"Изменилась версия игры.");
                    Directory.CreateDirectory(temp);staged=true;
                    Put(Join(temp,BindingFile),Encoding.ASCII.GetBytes(ed.Token));
                    Extract("launcher",Join(temp,LauncherName));Extract("renderer",Join(temp,"WalleSoft.dll"));
                    using(var payload=Resource("lab"))
                    using(var gz=new System.IO.Compression.GZipStream(payload,System.IO.Compression.CompressionMode.Decompress))
                    using(var lab=new FileStream(Join(temp,"VulkanLab.exe"),FileMode.CreateNew,FileAccess.Write))gz.CopyTo(lab);
                    Verify(Join(temp,"VulkanLab.exe"),LabHash);
                    Extract("notices",Join(temp,"VulkanLab-Notices.txt"));
                    Extract("readme",Join(temp,"README.md"));Verify(Join(temp,"WalleSoft.dll"),RendererHash);
                    Put(Join(temp,Marker),Encoding.ASCII.GetBytes("WALL-E Remastered | "+ed.Kind+" | 0.25.0"));
                    Bake(game,temp,report);
                    Validate(game,true);
                    Need(Inspect(game).Token==expected,"Во время установки изменился WALL-E.exe.");
                }
                report(96,remove?"Удаляем компоненты мода":"Устанавливаем лаунчер и графический модуль");
                Need(!Running("WALL-E-Launcher")&&!Running("VulkanLab")&&!Running("WALL-E"),"Игра или лаунчер открылись во время установки. Закройте их и повторите попытку.");
                if(Directory.Exists(target)){CheckContents(target);Directory.Move(target,previous);backed=true;}
                bool movedPack=false;
                try{
                    if(staged){
                        if(backed&&HasPack(previous)){
                            File.Move(Join(previous,"Textures4.bin"),Join(temp,"Textures4.bin"));
                            movedPack=true;
                        }
                        Directory.Move(temp,target);staged=false;
                    }
                }catch{
                    if(movedPack){
                        // Keep both directories for recovery if rollback itself fails.
                        staged=false;
                        File.Move(Join(temp,"Textures4.bin"),Join(previous,"Textures4.bin"));
                        staged=true;
                    }
                    if(backed&&!Directory.Exists(target))Directory.Move(previous,target);
                    throw;
                }
                if(backed)ClearOwned(previous,game);
            }finally{
                if(staged&&Directory.Exists(temp))ClearOwned(temp,game);
                guard.ReleaseMutex();
            }
        }
    }
    internal static string Link(string desktop,string game,bool remove){
        var exe=Join(Join(game,Folder),LauncherName);
        if(!remove)Need(File.Exists(exe)&&Ours(Path.GetDirectoryName(exe)),"Проверьте папку мода.");
        dynamic shell=Activator.CreateInstance(Type.GetTypeFromProgID("WScript.Shell",true));
        try{
            string free=null;
            var ed=remove?null:Bound(game);
            string[] steam={Title,Title+" (Steam)",Title+" (Steam 331750)"};
            string[] dvd={Title+" (DVD)",Title+" (DVD RU)"};
            string[] pc=Enumerable.Range(1,16).Select(i=>Title+" (PC"+(i==1?"":" "+i)+")").ToArray();
            var choices=remove?steam.Concat(dvd).Concat(pc).ToArray():ed.Steam?steam:ed.Dvd?dvd:pc;
            foreach(string name in choices){
                string file=Join(desktop,name+".lnk");
                if(!File.Exists(file)){if(free==null)free=file;continue;}
                dynamic existing=shell.CreateShortcut(file);
                string path=existing.TargetPath,detail=existing.Description;
                Marshal.FinalReleaseComObject(existing);
                if(!String.Equals(exe,path,StringComparison.OrdinalIgnoreCase)||(detail!="WALL-E Remastered | Steam 331750"&&detail!="WALL-E Remastered | DVD RU"&&detail!="WALL-E Remastered | PC"))continue;
                if(remove){File.Delete(file);continue;}
                free=file;break;
            }
            if(remove)return "";
            Need(free!=null,"Имена ярлыков уже заняты.");
            dynamic link=shell.CreateShortcut(free);
            link.TargetPath=exe;link.WorkingDirectory=Path.GetDirectoryName(exe);link.IconLocation=exe+",0";link.Arguments="";
            link.Description=ed.Other?"WALL-E Remastered | PC":ed.Dvd?"WALL-E Remastered | DVD RU":"WALL-E Remastered | Steam 331750";link.Save();Marshal.FinalReleaseComObject(link);
            Need(File.Exists(free),"Не удалось создать ярлык.");
            return free;
        }finally{Marshal.FinalReleaseComObject(shell);}
    }
}
