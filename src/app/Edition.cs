using System;
using System.IO;
using System.Text;
using System.Linq;
using System.Text.RegularExpressions;

partial class Mod {
    internal const string BindingFile="edition.ini";
    internal sealed class Edition {
        internal readonly string Kind, Digest;
        internal Edition(string kind,string digest){Kind=kind;Digest=digest;}
        internal bool Steam {get{return Kind=="331750";}}
        internal bool Dvd {get{return Kind=="DVD-RU";}}
        internal bool Other {get{return !Dvd&&!Steam;}}
        internal string Token {get{return Kind+"-"+Digest;}}
        internal string Label {get{return Steam?"Steam":Dvd?Ui.T("DVD · Россия"):Ui.T("Другая версия ПК");}}
        internal string UserFolder {get{return Title+(Steam?"":Dvd?" DVD":" PC "+Digest.Substring(0,12));}}
    }
    internal static Edition Inspect(string game){
        string exe=Join(game,"WALL-E.exe");Plain(exe);
        Need(File.Exists(exe),Ui.T("В выбранной папке нет WALL-E.exe."));
        string digest=HashFile(exe);
        if(digest==GameHash)return new Edition("331750",digest);
        if(digest==DvdHash){
            Verify(Join(game,"WALL-E.dll"),DvdLibrary);
            return new Edition("DVD-RU",digest);
        }
        // Read the PE header as data only. Unknown binaries are never loaded by setup.
        string bad=Ui.T("Для мода нужна 32-разрядная игра WALL-E для Windows (Direct3D 9). Проверьте WALL-E.exe.");
        using(var f=File.OpenRead(exe))using(var r=new BinaryReader(f)){
            Need(f.Length>=256 && r.ReadUInt16()==0x5a4d,bad);
            f.Position=60;int offset=r.ReadInt32();
            Need(offset>=64 && offset<=f.Length-248,bad);
            f.Position=offset;
            Need(r.ReadUInt32()==0x4550 && r.ReadUInt16()==0x14c,bad);
            int n=r.ReadUInt16();
            f.Position=offset+20;
            int size=r.ReadUInt16(),flags=r.ReadUInt16();
            Need(n>0 && n<=96 && size>=96 && (long)offset+24+size+n*40<=f.Length &&
                (flags&0x2002)==2 && r.ReadUInt16()==0x10b,bad);
        }
        return new Edition("PC",digest);
    }
    internal static Edition Bound(string game){
        string file=Join(Join(game,Folder),BindingFile);Plain(file);
        Need(File.Exists(file)&&new FileInfo(file).Length<128,Ui.T("Нет данных об издании. Переустановите мод."));
        var m=Regex.Match(File.ReadAllText(file),@"\A(331750|DVD-RU|PC)-([0-9a-f]{64})\z");
        Need(m.Success,Ui.T("Не удалось определить издание. Переустановите мод."));
        return new Edition(m.Groups[1].Value,m.Groups[2].Value);
    }
    internal static Edition Confirm(string game){
        var installed=Bound(game);
        Need(Inspect(game).Token==installed.Token,Ui.T("После установки изменился WALL-E.exe. Сначала переустановите мод для этой версии."));
        return installed;
    }
}

