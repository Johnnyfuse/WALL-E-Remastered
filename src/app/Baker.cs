using System;
using System.IO;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
partial class Mod {
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern IntPtr LoadLibraryEx(string path,IntPtr reserved,uint flags);
    [DllImport("kernel32.dll",CharSet=CharSet.Ansi,ExactSpelling=true)]
    static extern IntPtr GetProcAddress(IntPtr h,string name);
    [DllImport("kernel32.dll")]static extern bool FreeLibrary(IntPtr h);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    delegate int Generate(byte[] src,int dim,int fmt,uint id,[Out]byte[] dst,[Out]float[] ctrl);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    delegate int Rebuild(byte[] src,int dim,int fmt,uint id,[Out]byte[] dst);
    static string Str(BinaryReader r){return Encoding.UTF8.GetString(r.ReadBytes(r.ReadInt32()));}
    static uint Fnv(byte[] data){uint v=2166136261u;unchecked{for(int i=0;i<data.Length;i++)v=(v^data[i])*16777619u;}return v;}
    internal static void Extract(string key,string file){
        using(var s=Resource(key))using(var f=new FileStream(file,FileMode.CreateNew,FileAccess.Write)){s.CopyTo(f);f.Flush(true);}
    }
    const string Shared=@"DATAS\SHARED.DPC";
    const string SharedPixels="68cfef8b3204c0469514e312db3d1d5e77ff185631cbd9b34dde2f222a770c68";
    const string SteamPixels="91dfd433fdf212fce3b8ecb4b3b29c16e2eee57c9a2e4dac1ef0f3f1cdbc6335";
    static bool FontArchive(string name){
        return name==@"DATAS\FONTES.DPC"||name==@"DATAS\FONTESN.DPC";
    }
    static Dictionary<uint,uint[]> MapItems(BinaryReader r){
        int count=r.ReadInt32();
        var items=new Dictionary<uint,uint[]>();
        for(int i=0;i<count;i++){
            var id=r.ReadUInt32();
            items.Add(id,new uint[]{r.ReadUInt32(),r.ReadUInt32(),r.ReadUInt32(),r.ReadUInt32(),r.ReadUInt32()});
        }
        return items;
    }
    static string ArchivePath(string game,string name){
        string path=Join(game,name);
        Plain(Path.GetDirectoryName(path));Plain(path);
        Need(File.Exists(path),Ui.T("В игре отсутствует ")+name+Ui.T(". Проверьте целостность файлов игры."));
        return path;
    }
    // SHARED also carries language-specific data. Authenticate the decoded
    // top mip of each required texture in ID order, ignoring unrelated records.
    static SortedDictionary<uint,byte[]> SharedMaps(string path,Dictionary<uint,uint[]> items){
        string error=Ui.T("Не удалось прочитать текстуры DATAS\\SHARED.DPC. Проверьте целостность файлов игры.");
        byte[] data;
        using(var stream=File.OpenRead(path))using(var reader=new BinaryReader(stream)){
            Need(stream.Length>=2048&&stream.Length<=8*1024*1024,error);
            data=reader.ReadBytes((int)stream.Length);
        }
        var result=new SortedDictionary<uint,byte[]>();
        try{
            ReadDpc(data,(kind,id)=>kind==0x57b1f99e&&items.ContainsKey(id),(id,bytes)=>{
                var item=items[id];
                int pixels=(int)(item[1]*item[1]),size=item[2]==1?pixels/2:pixels;
                Need(!result.ContainsKey(id)&&bytes.Length>=145+size,error);
                var rgb=new byte[size];Buffer.BlockCopy(bytes,145,rgb,0,size);
                result.Add(id,rgb);
            },65536);
        }catch(InvalidDataException){throw new InvalidDataException(error);}
        using(var pixels=new MemoryStream()){
            foreach(byte[] bytes in result.Values)pixels.Write(bytes,0,bytes.Length);
            Need(result.Count==items.Count,error);
            string digest=Hash(pixels.ToArray());
            Need(digest==SharedPixels||digest==SteamPixels,
                Ui.T("Неизвестный набор текстур DATAS\\SHARED.DPC (")+digest.Substring(0,12)+Ui.T("). Сообщите код и язык игры автору мода."));
        }
        return result;
    }
    internal static void CheckArchives(string game){
        using(var r=new BinaryReader(Resource("maps"))){
            while(r.BaseStream.Position<r.BaseStream.Length){
                var name=Str(r);var hash=Str(r);
                var items=MapItems(r);
                if(FontArchive(name))continue;
                var path=ArchivePath(game,name);
                if(name==Shared)SharedMaps(path,items);
                else Need(HashFile(path)==hash,Ui.T("Архив ")+name+Ui.T(" отличается от поддерживаемой версии. Проверьте целостность файлов игры."));
            }
        }
    }
    internal static void Bake(string game,string target,Action<int,string> report){
        string file=Join(target,"BuildMaps.dll"),bank=Join(target,"surfaces.bin");
        Extract("bake",file);Verify(file,BakeHash);
        var lib=LoadLibraryEx(file,IntPtr.Zero,0x800);
        Need(lib!=IntPtr.Zero,Ui.T("Не удалось загрузить генератор материалов."));
        try{
            var generate=(Generate)Marshal.GetDelegateForFunctionPointer(GetProcAddress(lib,"generate"),typeof(Generate));
            var rebuild=(Rebuild)Marshal.GetDelegateForFunctionPointer(GetProcAddress(lib,"rebuild"),typeof(Rebuild));
            const long maps=1018489728;
            var kinds=new SortedDictionary<uint,byte>();
            // Keep offsets, material presets and sorted class indices stable.
            // Only verified SHARED variants may supply alternate texture IDs.
            using(var overrides=new MemoryStream())
            using(var records=new BinaryWriter(overrides))
            using(var index=new BinaryReader(Resource("maps")))
            using(var output=new FileStream(bank,FileMode.CreateNew,FileAccess.Write,FileShare.None,131072)){
                int total=0,last=-1,colours=0;
                while(index.BaseStream.Position<index.BaseStream.Length){
                    string name=Str(index),hash=Str(index);
                    var items=MapItems(index);
                    if(FontArchive(name)){
                        // Leave sparse zero ranges in both planes. Keep the old
                        // sorted class table and x4 cache offsets stable.
                        foreach(var slot in items.Values)kinds.Add(slot[0],255);
                        continue;
                    }
                    var path=ArchivePath(game,name);
                    Action<uint,byte[]> bake=(id,src)=>{
                        var item=items[id];int dim=(int)item[1],fmt=(int)item[2];
                        int pixels=dim*dim;
                        byte[] dst=new byte[pixels*8];
                        uint input=Fnv(src);
                        bool alternate=name==Shared&&input!=item[0];
                        Need(alternate||input==item[0],Ui.T("Изменена текстура в ")+name);
                        float[] controls=new float[8];
                        int kind=generate(src,dim,fmt,item[0],dst,controls);
                        uint check=Fnv(dst);
                        Need(kind>=0&&(alternate||check==item[4]),Ui.T("Не удалось построить карты материала для ")+name);
                        if(alternate){
                            records.Write(input);records.Write(item[0]);records.Write(check);
                            foreach(float value in controls)records.Write(value);
                        }
                        kinds.Add(item[0],(byte)(kind%10));
                        if(output.Position!=item[3])output.Position=item[3];
                        output.Write(dst,0,dst.Length);
                        int step=(int)(output.Position*83/maps);
                        byte[] rgb=new byte[pixels*4];
                        int ok=rebuild(src,dim,fmt,item[0],rgb);
                        Need(ok>=0,Ui.T("Не удалось восстановить текстуру для ")+name);
                        colours+=ok;
                        output.Position=maps+item[3]/2;
                        output.Write(rgb,0,rgb.Length);
                        total++;
                        if(step>last){report(6+step,Ui.T("Цвет, рельеф и PBR   ·   ")+total+" / 4128");last=step;}
                    };
                    if(name==Shared){
                        foreach(var pair in SharedMaps(path,items))bake(pair.Key,pair.Value);
                    }else{
                        ReadDpc(Archive(path,hash),(kind,id)=>kind==0x57b1f99e&&items.ContainsKey(id),(id,data)=>{
                            var item=items[id];int dim=(int)item[1],fmt=(int)item[2],pixels=dim*dim;
                            byte[] src=new byte[fmt==1?pixels/2:fmt==5?pixels:fmt==16?pixels*2:pixels*4];
                            Buffer.BlockCopy(data,fmt==1||fmt==5?145:fmt==16?17:16,src,0,src.Length);
                            bake(id,src);
                        });
                    }
                }
                Need(total==4128&&kinds.Count==4131&&colours==3859&&output.Length==maps+maps/2,Ui.T("Неполный набор карт."));
                output.Position=output.Length;
                using(var atlas=Resource("atlas"))atlas.CopyTo(output);
                foreach(byte kind in kinds.Values)output.WriteByte(kind);
                Need(output.Length==maps+maps/2+512*512*4+4131,Ui.T("Неполный атлас материалов."));
                records.Flush();
                if(overrides.Length!=0){
                    Need(overrides.Length==83*44,Ui.T("Неполная таблица текстур Steam."));
                    output.Write(Encoding.ASCII.GetBytes("SHR2"),0,4);
                    overrides.Position=0;overrides.CopyTo(output);
                }
            }
        } finally{FreeLibrary(lib);File.Delete(file);}
        report(91,Ui.T("Проверяем 4 128 комплектов карт"));VerifyBank(bank);
    }
}
