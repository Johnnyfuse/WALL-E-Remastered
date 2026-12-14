using System;
using System.IO;
using System.Collections.Generic;
using System.Text;
using System.Reflection;
using System.Security.Cryptography;
using System.Linq;
using System.Diagnostics;
partial class Mod {
    internal const string Title="WALL-E Remastered", LauncherName="WALL-E-Launcher.exe", Folder="Remastered";
    internal static string Join(string a,string b){return Path.Combine(a,b);}
    internal static string Hex(byte[] data){return BitConverter.ToString(data).Replace("-","").ToLowerInvariant();}
    internal static string Hash(byte[] data){using(var h=SHA256.Create())return Hex(h.ComputeHash(data));}
    internal static string HashFile(string p){using(var h=SHA256.Create())using(var f=File.OpenRead(p))return Hex(h.ComputeHash(f));}
    internal static void Need(bool ok,string msg){if(!ok)throw new InvalidDataException(msg);}
    internal static void Plain(string path){
        if(File.Exists(path)||Directory.Exists(path))Need((File.GetAttributes(path)&FileAttributes.ReparsePoint)==0,Ui.T("Ссылка вместо файла или папки. Проверьте путь ")+path);
    }
    internal static void Verify(string p,string hash){
        Plain(p); Need(File.Exists(p)&&HashFile(p)==hash,Ui.T("Файл отсутствует или отличается от поддерживаемой версии игры. Проверьте ")+p);
    }
    internal static void VerifyBank(string file){
        Plain(file);
        string digest=HashFile(file);
        Need(digest==BankHash||digest==SteamBankHash,Ui.T("Ошибка проверки surfaces.bin. Переустановите мод для своей версии игры."));
    }
    internal static bool Running(string name){var list=Process.GetProcessesByName(name);foreach(var p in list)p.Dispose();return list.Length!=0;}
    internal static string Shaders(string game){return Join(Directory.GetParent(game).FullName,@"LIBPC_Common\shaders");}
    internal static Stream Resource(string key){return Assembly.GetExecutingAssembly().GetManifestResourceStream(key);}
    internal static string[][] Patches(){
        using(var r=new StreamReader(Resource("patch")))return r.ReadToEnd().Trim().Split('\n').Select(x=>x.Trim().Split('|')).ToArray();
    }
    internal const string DvdHash="0be82bb83bfdbf6c32ce0b0d26a72cf87bc811396bfe724debd2f4293732681d",DvdLibrary="d92738f15910196f9ff6bec5f645c3e3ea1dd1bf52f03a0d7cb0b6eb4697dd3d";
    internal static void Validate(string game,bool stock){
        Need(Environment.Is64BitOperatingSystem,Ui.T("Требуется 64-разрядная версия Windows."));
        Need(!Running("WALL-E"),Ui.T("Сначала закройте WALL-E."));
        Need(game.Length<174,Ui.T("Слишком длинный путь. Переместите игру в папку с более коротким путём."));
        Plain(game);Plain(Directory.GetParent(game).FullName);
        if(!stock)return;
        var sh=Shaders(game);Plain(Directory.GetParent(sh).FullName);Plain(sh);
        var dx=Join(game,"d3d9.dll");
        Need(!File.Exists(dx)&&!Directory.Exists(dx),Ui.T("Рядом с игрой уже есть d3d9.dll. Восстановите предыдущий сеанс или отключите другой графический мод."));
        foreach(var p in Patches())Verify(Join(sh,p[0]),p[1]);
    }
    internal static bool Writable(string dir){
        try{using(var f=new FileStream(Join(dir,".walle-"+Guid.NewGuid().ToString("N")),FileMode.CreateNew,FileAccess.Write,FileShare.None,1,FileOptions.DeleteOnClose)){}return true;}
        catch(UnauthorizedAccessException){return false;}
    }
    internal static void Put(string file,byte[] bytes){
        using(var f=new FileStream(file,FileMode.CreateNew,FileAccess.Write,FileShare.None)){f.Write(bytes,0,bytes.Length);f.Flush(true);}
    }
    internal static byte[] Archive(string file,string hash){
        var a=File.ReadAllBytes(file);Need(Hash(a)==hash,Ui.T("Отличается архив игры. Проверьте исходные файлы игры. ")+file);return a;
    }
    internal static int I(byte[] a,int i){return BitConverter.ToInt32(a,i);}
    internal static uint U(byte[] a,int i){return BitConverter.ToUInt32(a,i);}
    internal static void ReadDpc(byte[] a,Func<uint,uint,bool> select,Action<uint,byte[]> found,int limit=32*1024*1024){
        string error=Ui.T("Неверная структура игрового архива.");
        Need(a.Length>=2048&&I(a,260)>=0&&I(a,260)<=(2048-288)/24,error);
        int start=2048;
        for(int block=0;block<I(a,260);block++){
            int row=288+block*24,pos=start,len=I(a,row+4);
            Need(len>=0&&len<=a.Length-start&&I(a,row)>=0&&I(a,row)<=len/24,error);
            int end=start+len;
            for(int n=0;n<I(a,row);n++){
                Need(pos<=end-24,error);
                int record=I(a,pos);
                Need(record>=0&&record<=end-pos-24,error);
                uint id=U(a,pos+20);
                if(select(U(a,pos+16),id)){
                    int meta=I(a,pos+4),size=I(a,pos+8),packed=I(a,pos+12);
                    Need(meta>=0&&meta<=record&&size>=0&&size<=limit&&packed>=0,error);
                    Need(packed==0?size<=record-meta:packed>=8&&packed<=record-meta,error);
                    int source=pos+24+meta;
                    var bytes=new byte[size];
                    if(packed==0)Buffer.BlockCopy(a,source,bytes,0,size);
                    else{
                        int i=source+8,j=0,stop=source+packed;
                        while(j<size){
                            Need(i<=stop-4,error);
                            uint bits=0;for(int k=0;k<4;k++)bits=(bits<<8)|a[i++];
                            int width=14-(int)(bits&3);
                            for(int k=0;k<30&&j<size;k++,bits<<=1){
                                Need(i<stop,error);
                                if((bits&0x80000000u)==0){bytes[j++]=a[i++];continue;}
                                Need(i<=stop-2,error);
                                int word=(a[i++]<<8)|a[i++],back=(word&((1<<width)-1))+1;
                                int count=3+(word>>width);
                                Need(back<=j&&count<=size-j,error);
                                for(int b=0;b<count;b++,j++)bytes[j]=bytes[j-back];
                            }
                        }
                        Need(i==stop,error);
                    }
                    found(id,bytes);
                }
                pos+=24+record;
            }
            start=end;
        }
    }
}
