// Compile with .NET Framework 4.8 csc /platform:x64. See docs/BUILD.md.
// The two inputs must be real game folders. The test writes only to %TEMP%.
using System;
using System.Collections.Generic;
using System.IO;
using System.Reflection;

class SharedArchives {
    static Type mod;
    static object Call(string name,params object[] args){
        return mod.GetMethod(name,BindingFlags.Static|BindingFlags.NonPublic).Invoke(null,args);
    }
    static void Require(bool ok,string message){
        if(!ok)throw new InvalidDataException(message);
    }
    static Dictionary<uint,uint[]> SharedIndex(){
        using(var r=new BinaryReader((Stream)Call("Resource","maps"))){
            while(r.BaseStream.Position<r.BaseStream.Length){
                string name=(string)Call("Str",r);
                Call("Str",r);
                var index=(Dictionary<uint,uint[]>)Call("MapItems",r);
                if(name==@"DATAS\SHARED.DPC")return index;
            }
        }
        throw new InvalidDataException("Missing SHARED index");
    }
    static void Check(string root,bool steam){
        string source=Path.Combine(root,@"DATAS\SHARED.DPC");
        string expected=steam?"1b8983dd9f335c438156a05257eb3da82efc7aded6f2679631ad5ad1cafe96e1":
                              "9c66da46bac5d605e58215576c23b72284ed6d3228aa0fb3953a28a2a3332c5e";
        Require((string)Call("HashFile",source)==expected,"Use the original fixture for "+root);
        Call("CheckArchives",root);
        var index=SharedIndex();
        var textures=(SortedDictionary<uint,byte[]>)Call("SharedMaps",source,index);
        int count=0;
        foreach(var pair in textures)if((uint)Call("Fnv",pair.Value)!=index[pair.Key][0])count++;
        Require(textures.Count==101&&count==(steam?83:0),"Unexpected texture set");
        // Flip a pixel in an uncompressed, indexed texture in a temporary copy.
        var data=File.ReadAllBytes(source);
        Func<int,int> read=i=>BitConverter.ToInt32(data,i);
        int start=2048,offset=-1;
        for(int block=0;block<read(260);block++){
            int row=288+24*block,pos=start;
            for(int j=0;j<read(row);j++){
                if(read(pos+16)==0x57b1f99e&&read(pos+12)==0&&index.ContainsKey(BitConverter.ToUInt32(data,pos+20)))
                    offset=pos+24+read(pos+4)+145;
                pos+=24+read(pos);
            }
            start+=read(row+4);
        }
        Require(offset>0,"Missing test pixel");
        string copy=Path.GetTempFileName();
        try{
            data[offset]^=1;
            File.WriteAllBytes(copy,data);
            try{Call("SharedMaps",copy,index);throw new Exception("Modified pixels accepted");}
            catch(TargetInvocationException ex){Require(ex.InnerException is InvalidDataException,"Unexpected error");}
        }finally{File.Delete(copy);}
        Console.WriteLine("PASS {0} / {1} maps, {2} variants, modified pixel rejected",steam?"Steam":"localized",textures.Count,count);
    }
    static int Main(string[] args){
        try{
            if(args.Length!=3)throw new ArgumentException("SharedArchives.exe <built setup> <Steam folder> <localized folder>");
            mod=Assembly.LoadFile(Path.GetFullPath(args[0])).GetType("Mod",true);
            Check(args[1],true);Check(args[2],false);
            return 0;
        }catch(Exception e){Console.Error.WriteLine(e.GetBaseException().Message);return 1;}
    }
}
