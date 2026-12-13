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
    internal static void CheckArchives(string game){
        using(var r=new BinaryReader(Resource("maps"))){
            while(r.BaseStream.Position<r.BaseStream.Length){
                var name=Str(r);var hash=Str(r);
                var path=Join(game,name);Plain(Path.GetDirectoryName(path));Plain(path);
                Need(File.Exists(path)&&HashFile(path)==hash,"Для этой версии мода нужен исходный архив "+name+". Архив отсутствует или отличается.");
                r.BaseStream.Seek(24L*r.ReadInt32(),SeekOrigin.Current);
            }
        }
    }
    internal static void Bake(string game,string target,Action<int,string> report){
        string file=Join(target,"BuildMaps.dll"),bank=Join(target,"surfaces.bin");
        Extract("bake",file);Verify(file,BakeHash);
        var lib=LoadLibraryEx(file,IntPtr.Zero,0x800);
        Need(lib!=IntPtr.Zero,"Не удалось загрузить генератор материалов.");
        try{
            var generate=(Generate)Marshal.GetDelegateForFunctionPointer(GetProcAddress(lib,"generate"),typeof(Generate));
            var rebuild=(Rebuild)Marshal.GetDelegateForFunctionPointer(GetProcAddress(lib,"rebuild"),typeof(Rebuild));
            const long maps=1018489728;
            var kinds=new SortedDictionary<uint,byte>();
            using(var index=new BinaryReader(Resource("maps")))
            using(var output=new FileStream(bank,FileMode.CreateNew,FileAccess.Write,FileShare.None,131072)){
                int total=0,last=-1,colours=0;
                while(index.BaseStream.Position<index.BaseStream.Length){
                    string name=Str(index),hash=Str(index);
                    int count=index.ReadInt32();
                    var items=new Dictionary<uint,uint[]>();
                    for(int i=0;i<count;i++){
                        var id=index.ReadUInt32();
                        items.Add(id,new uint[]{index.ReadUInt32(),index.ReadUInt32(),index.ReadUInt32(),index.ReadUInt32(),index.ReadUInt32()});
                    }
                    ReadDpc(Archive(Join(game,name),hash),(kind,id)=>kind==0x57b1f99e&&items.ContainsKey(id),(id,a)=>{
                        var item=items[id];int dim=(int)item[1],fmt=(int)item[2];
                        int pixels=dim*dim;
                        byte[] src=new byte[fmt==1?pixels/2:fmt==5?pixels:fmt==16?pixels*2:pixels*4],dst=new byte[pixels*8];
                        Buffer.BlockCopy(a,fmt==1||fmt==5?145:fmt==16?17:16,src,0,src.Length);
                        int kind=generate(src,dim,fmt,item[0],dst,new float[8]);
                        Need(Fnv(src)==item[0]&&kind>=0&&Fnv(dst)==item[4],"Не удалось построить карты материала для "+name);
                        kinds.Add(item[0],(byte)(kind%10));
                        if(output.Position!=item[3])output.Position=item[3];
                        output.Write(dst,0,dst.Length);
                        int step=(int)(output.Position*83/maps);
                        byte[] rgb=new byte[pixels*4];
                        int ok=rebuild(src,dim,fmt,item[0],rgb);
                        Need(ok>=0,"Не удалось восстановить текстуру для "+name);
                        colours+=ok;
                        output.Position=maps+item[3]/2;
                        output.Write(rgb,0,rgb.Length);
                        total++;
                        if(step>last){report(6+step,"Цвет, рельеф и PBR   ·   "+total+" / 4131");last=step;}
                    });
                }
                Need(total==4131&&colours==3859&&output.Length==maps+maps/2,"Неполный набор карт.");
                output.Position=output.Length;
                using(var atlas=Resource("atlas"))atlas.CopyTo(output);
                foreach(byte kind in kinds.Values)output.WriteByte(kind);
                Need(output.Length==maps+maps/2+512*512*4+4131,"Неполный атлас материалов.");
            }
        } finally{FreeLibrary(lib);File.Delete(file);}
        report(91,"Проверяем 4 131 комплект карт");Verify(bank,BankHash);
    }
}
