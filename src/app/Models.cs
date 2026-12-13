using System;
using System.IO;
using System.Collections.Generic;
partial class Launcher {
    // Decode only the colour layer. The original alpha is a material parameter.
    static void Decode(BinaryWriter output,byte[] data){
        int dim=Mod.I(data,0),stride=data[104]=='5'?16:8;
        byte[] pixels=new byte[dim*dim*4];
        int pos=145+stride-8;
        for(int y=0;y<dim;y+=4)for(int x=0;x<dim;x+=4,pos+=stride){
            int a=BitConverter.ToUInt16(data,pos),b=BitConverter.ToUInt16(data,pos+2);
            for(int k=0;k<3;k++){
                int mask=k==1?63:31,shift=k==2?11:k*5;
                int c=(a>>shift)&mask,d=(b>>shift)&mask;
                c=(c<<3-k%2)|(c>>(k==1?4:2));d=(d<<3-k%2)|(d>>(k==1?4:2));
                bool four=a>b||stride==16;
                for(int row=0;row<4;row++)for(int col=0;col<4;col++){
                    int n=(data[pos+4+row]>>(2*col))&3;
                    pixels[4*((y+row)*dim+x+col)+k]=(byte)(n==0?c:n==1?d:n==2?(four?(2*c+d)/3:(c+d)/2):(four?(c+2*d)/3:0));
                }
            }
        }
        output.Write(dim);output.Write(dim);output.Write(pixels);
    }
    void LoadModels(){
        string game=Directory.GetParent(work).FullName;
        for(int h=0;h<2;h++){
            bool eve=h==1;
            var dpc=Mod.Archive(Mod.Join(game,eve?@"DATAS\P_EVE.DPC":@"DATAS\P_WALLE.DPC"),eve?Mod.EveHash:Mod.WallHash);
            var records=new Dictionary<uint,byte[]>();
            Mod.ReadDpc(dpc,(kind,key)=>kind==0x52b12eb5||kind==0x57b1f99e,(key,data)=>records[key]=data);
            var model=records[eve?0x5783a1a6u:0x8f325675u];
            int n=eve?1510:3038,count=eve?4419:8322;
            uint[] groups=eve?new uint[]{0,3042,0,3042,198,1,3240,381,0,3621,798,0xffffffff}:
                new uint[]{0,846,0x821eaaba,846,1116,0x085a7f89,1962,6,0x5531e9f1,1968,6,0x5ac73573,
                1974,4524,0xb5e7a79d,6498,732,0x69396bd7,7230,384,0xb9bb0083,7614,144,0x3497c56f,
                7758,384,0xb9bb0083,8142,144,0x3497c56f,8286,36,0x2bc013c7};
            using(var stream=new MemoryStream())
            using(var output=new BinaryWriter(stream)){
                output.Write(n);output.Write(count);output.Write(groups.Length/3);
                output.Write(model,eve?5088:10628,n*60);output.Write(model,eve?95700:192920,2*count);
                for(int j=0;j<groups.Length;j+=3){
                    uint id=groups[j+2];
                    output.Write(groups[j]);output.Write(groups[j+1]);output.Write(id);
                    if(id>1&&id!=0xffffffff)Decode(output,records[id]);
                }
                stream.Position=0;ReadModel(new BinaryReader(stream),h);
            }
        }
    }
}
