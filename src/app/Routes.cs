using System;
using System.IO;
using System.Text;
using System.Linq;
using System.Text.RegularExpressions;
using System.Globalization;
using System.Collections.Generic;

internal sealed class Route {
    internal readonly int Id,Category;
    internal readonly string Code,Level,Chapter,Actor,TextId,Title,First,End,Movie,Missions;
    internal Route(string row,int id){
        string[] a=row.Split('|');
        Id=id;Category=int.Parse(a[0]);Code=a[1];Level=a[2];Chapter=a[3];Actor=a[4];
        TextId=a[5];Title=a[6];First=a[7];End=a[8];Movie=a[9];Missions=a[10];
    }
    internal string Map {get{return Code=="MP_SHOOT"?"MG_SHIP":Code;}}
    internal bool Allow(string actor){
        if(Code=="WO_EXTIN"&&actor=="P_WA_EXT")return false;
        if(actor==Actor)return true;
        if(Code=="CO_PLAHI"&&actor=="P_WCLEAN")return false;
        if(Code=="WO_EARTH"&&actor=="P_EVE")return false;
        return true;
    }
    internal static readonly string[] Actors={"","P_WALLE","P_WCLEAN","P_EVE","P_EVEW","P_WOFI","P_WA_EXT","P_WLIGHT","P_W_BLUE","P_W_BUTT"};
    internal static readonly string[] Names={"По сценарию","ВАЛЛ-И","ВАЛЛ-И · чистый","ЕВА","ЕВА и ВАЛЛ-И","ВАЛЛ-И · финал","ВАЛЛ-И · огнетушитель","ВАЛЛ-И · фонарь","ВАЛЛ-И · синий","ВАЛЛ-И · кнопка"};
    internal static string Name(string actor){return Ui.T(Names[Array.IndexOf(Actors,actor)]);}
    internal static string SearchNames(string actor){
        var name=Names[Array.IndexOf(Actors,actor)];
        return name+" "+Ui.En(name);
    }
    internal static readonly Route[] All=Read();
    static Route[] Read(){
        using(var r=new StreamReader(Mod.Resource("routes"),Encoding.UTF8))
            return r.ReadToEnd().TrimEnd('\r','\n').Split('\n').Select((line,id)=>new Route(line.TrimEnd('\r'),id)).ToArray();
    }
}
partial class Mod {
    static readonly string[] ScriptNames={"user.tsc","init.tsc",@"GameTsc\LoadTsc.tsc",@"GameTsc\Story\Chapters.tsc",@"GameTsc\Story\Events.tsc",@"GameTsc\Story\Levels.tsc"};
    static readonly Encoding ScriptEncoding=Encoding.GetEncoding(28591);
    static string ReadScript(int i){
        string p=Join(Game,ScriptNames[i]); Plain(p);
        byte[] data=File.ReadAllBytes(p);Need(Hash(data)==ScriptHashes[i],Ui.T("Изменён сценарий ")+ScriptNames[i]+Ui.T(". Проверьте файлы игры."));return ScriptEncoding.GetString(data);
    }
    static int[] DecodeRoute(string code){
        Need(Regex.IsMatch(code,@"\A[0-9]{1,2}(\.[0-9]{1,3}){4}\z"),Ui.T("Неверный формат условий."));
        var a=code.Split('.').Select(n=>int.Parse(n,CultureInfo.InvariantCulture)).ToArray();
        Need(a[0]<Route.All.Length&&a[1]<Route.Actors.Length&&a[2]<=100&&a[2]%5==0&&a[3]<=12&&a[4]<=1,Ui.T("Недопустимые условия."));
        var m=Route.All[a[0]];
        Need(a[1]==0||m.Allow(Route.Actors[a[1]]),Ui.T("Эта модель несовместима с картой."));
        return a;
    }
    static string Substitute(string text,string pattern,string change){
        var re=new Regex(pattern,RegexOptions.Multiline|RegexOptions.IgnoreCase|RegexOptions.CultureInvariant);
        Need(re.Matches(text).Count==1,Ui.T("Структура сценария отличается от поддерживаемой сборки."));
        return re.Replace(text,m=>change);
    }
    static byte[][] Compose(string code){
        int[] a=DecodeRoute(code);Route r=Route.All[a[0]];
        string actor=a[1]==0?r.Actor:Route.Actors[a[1]];
        int life=a[2],laser=a[3];bool skip=a[4]==1;
        Plain(Join(Game,"GameTsc"));Plain(Join(Game,@"GameTsc\Story"));
        Plain(Join(Game,"WORLD"));Plain(Join(Game,"DATAS"));
        string world=Join(Game,@"WORLD\"+r.Map+".DPC"),model=Join(Game,@"DATAS\"+actor+".DPC");
        Plain(world);Plain(model);
        ReadScript(5);
        Need(File.Exists(world)&&File.Exists(model),Ui.T("Не найдены ресурсы карты или героя."));
        string user=ReadScript(0),init=ReadScript(1);
        string chapter=r.Chapter;
        if(a[1]+life+laser!=0||(chapter==""&&r.Category!=4)){
            string load=ReadScript(2).Replace("%1","Story").Replace("%2","Story");
            string chapters=ReadScript(3);
            if(chapter==""){
                chapter="C_DEVTEST";
                chapters+="\r\nAddChapter "+chapter+" "+r.TextId+" "+r.Map+" "+actor+"\r\n";
                if(r.First!="")chapters+="AddChapterMissionOpen "+chapter+" "+r.Map+" MISSION_"+r.First+" OPEN\r\n";
            }else if(a[1]!=0){
                chapters=Substitute(chapters,@"^AddChapter[ \t]+"+chapter+@"[ \t]+[^\r\n]+",
                    "AddChapter "+chapter+" "+r.TextId+" "+r.Level+" "+actor);
            }
            if(life>0){
                chapters=Regex.Replace(chapters,@"(?im)^SetInitLIFEForChapter[ \t]+"+chapter+@"[ \t]+[^\r\n]*","");
                chapters+="\r\nSetInitLIFEForChapter "+chapter+" "+(life/100.0).ToString("0.##",CultureInfo.InvariantCulture)+"\r\n";
            }
            if(laser!=0){
                chapters=Regex.Replace(chapters,@"(?im)^(DisableABILITIESForChapter|SetInitLASERForChapter)[ \t]+"+chapter+@"[ \t]+[^\r\n]*","");
                if(laser==1)chapters+="\r\nDisableABILITIESForChapter "+chapter+" ABILITY_LASER\r\n";
                else {
                    string events=Substitute(ReadScript(4),@"^UnlockNeed[ \t]+ABILITY[ \t]+LASER[ \t]+[^\r\n]*","UnlockNeed ABILITY LASER ALWAYS");
                    load=Substitute(load,@"^BSource[ \t]+GameTsc\\Story\\Events\.tsc[^\r\n]*",events);
                }
                chapters+="\r\nSetInitLASERForChapter "+chapter+" "+(Math.Max(0,laser-2)/10.0).ToString("0.#",CultureInfo.InvariantCulture)+"\r\n";
            }
            load=Substitute(load,@"^BSource[ \t]+GameTsc\\Story\\Chapters\.tsc[^\r\n]*",chapters);
            user=Substitute(user,@"^BSource[ \t]+GameTsc\\LoadTsc\.tsc[^\r\n]*",load);
        }
        string command=chapter!=""?"PlayChapter "+chapter:"PlayLevel "+r.Map;
        user=Substitute(user,@"^PlayLevel[ \t]+MENU[ \t]*\r?$",(skip?"DisableMovie ON\r\n":"")+command+"\r");
        init=Substitute(init,@"^ChoosePlayMovie[ \t]+LOGO[^\r\n]*","// startup logo");
        return new[]{ScriptEncoding.GetBytes(user),ScriptEncoding.GetBytes(init)};
    }
    static void StageRoute(string code){
        if(code==null)return;
        var data=Compose(code);
        for(int i=0;i<2;i++){
            string name=ScriptNames[i],src=Join(Game,name),copy=InSession(name+".original");
            File.Copy(src,copy);Verify(copy,ScriptHashes[i]);
            Put(InSession(name+".new"),data[i]);
            Put(InSession(name+".sha256"),Encoding.ASCII.GetBytes(Hash(data[i])));
        }
        Put(InSession("route"),Encoding.ASCII.GetBytes(code));
    }
    static void ApplyRoute(string code){
        if(code==null)return;
        for(int i=1;i>=0;i--){
            string n=ScriptNames[i],dst=Join(Game,n),src=InSession(n+".new");
            string expected=File.ReadAllText(InSession(n+".sha256"));
            Verify(src,expected);Verify(dst,ScriptHashes[i]);
            File.Replace(src,dst,null);Verify(dst,expected);
        }
    }
    static void RestoreRoute(){
        for(int i=0;i<2;i++){
            string n=ScriptNames[i],dst=Join(Game,n),copy=InSession(n+".original");
            if(File.Exists(copy)&&File.Exists(InSession("route"))){
                Plain(dst);Plain(copy);
                if(!File.Exists(dst)||HashFile(dst)!=ScriptHashes[i]){
                    Verify(copy,ScriptHashes[i]);
                    if(File.Exists(dst)){
                        Verify(dst,File.ReadAllText(InSession(n+".sha256")));
                        File.Replace(copy,dst,null);
                    }else File.Move(copy,dst);
                    Verify(dst,ScriptHashes[i]);
                }
            }
            foreach(string ext in new[]{".new",".original",".sha256"})File.Delete(InSession(n+ext));
        }
        File.Delete(InSession("route"));
    }
}
