using System;
using System.IO;
using System.Text;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Media3D;
using System.Windows.Media.Imaging;
using System.Windows.Automation;
using System.Diagnostics;
using System.Collections.Generic;
using System.Threading.Tasks;

partial class Launcher {
    readonly int[] sticker={0,0},size={100,100},side={0,0};
    readonly string[] labels={"Без наклейки","Дополнительная жизнь","Орбита","Ускорение","Пиксельный призрак","Росток","Свой PNG"};
    readonly Button[] decals=new Button[7];
    readonly BitmapSource[] art=new BitmapSource[7];
    readonly BitmapSource[] customArt=new BitmapSource[2];
    readonly byte[][] customData=new byte[2][];
    void RestorePng(int h,string encoded){
        try{
            if(encoded.Length>87400)return;
            var bytes=Convert.FromBase64String(encoded);
            if(bytes.Length!=65536)return;
            customArt[h]=BitmapSource.Create(128,128,96,96,PixelFormats.Pbgra32,null,bytes,512);
            customArt[h].Freeze();customData[h]=bytes;
        }catch(FormatException){}
    }
    void Import(){
        var dlg=new Microsoft.Win32.OpenFileDialog {Title=Ui.T("Наклейка для ")+(hero==0?Ui.T("ВАЛЛ-И"):Ui.T("ЕВЫ")),Filter=Ui.T("Изображение PNG|*.png"),CheckFileExists=true};
        if(dlg.ShowDialog(w)!=true)return;
        try{LoadPng(dlg.FileName);}catch(Exception){
            MessageBox.Show(w,Ui.T("Выберите PNG до 8 МБ и 4096 × 4096 пикселей с видимым рисунком."),AppName,MessageBoxButton.OK,MessageBoxImage.Warning);
        }
    }
    void LoadPng(string path){
        using(var f=File.OpenRead(path)){
            if(f.Length>8388608)throw new InvalidDataException();
            var b=new PngBitmapDecoder(f,BitmapCreateOptions.PreservePixelFormat,BitmapCacheOption.OnDemand).Frames[0];
            int x=b.PixelWidth,y=b.PixelHeight;
            if(x>4096||y>4096||x<1||y<1)throw new InvalidDataException();
            double scale=116.0/Math.Max(x,y);
            var v=new DrawingVisual();
            using(var dc=v.RenderOpen())dc.DrawImage(b,new Rect(64-x*scale/2,64-y*scale/2,x*scale,y*scale));
            var bmp=new RenderTargetBitmap(128,128,96,96,PixelFormats.Pbgra32);bmp.Render(v);bmp.Freeze();
            byte[] raw=new byte[65536];bmp.CopyPixels(raw,512,0);
            bool visible=false;for(int i=3;i<raw.Length;i+=4)if(raw[i]>4){visible=true;break;}
            if(!visible)throw new InvalidDataException();
            customData[hero]=raw;customArt[hero]=bmp;sticker[hero]=6;FaceSticker();UpdateUnit();Changed();
        }
    }
    readonly Model3DGroup[] robots=new Model3DGroup[2];
    readonly MeshGeometry3D[] shellMesh=new MeshGeometry3D[2];
    readonly ModelVisual3D unit=new ModelVisual3D();
    double yaw,pitch,zoom;
    Point lastMouse;
    bool loading;
    void ReadWorkshop(Dictionary<string,int> data){
        Func<string,int,int,int,int> field=(k,lo,hi,def)=>{int x;return data.TryGetValue(k,out x)&&x>=lo&&x<=hi?x:def;};
        hero=field("WorkshopHero",0,1,0);
        for(int i=0;i<2;i++){
            sticker[i]=field("WorkshopDecal"+i,0,customArt[i]==null?5:6,0);size[i]=field("WorkshopSize"+i,50,120,100);side[i]=field("WorkshopBack"+i,0,1,0);
        }
    }
    void WriteWorkshop(StringBuilder b){
        b.AppendLine("[Art]");
        for(int i=0;i<2;i++)if(customData[i]!=null)b.AppendLine("Image"+i+"="+Convert.ToBase64String(customData[i]));
        b.AppendLine("[Workshop]").AppendLine("Hero="+hero);
        for(int i=0;i<2;i++)b.AppendLine("Decal"+i+"="+sticker[i]).AppendLine("Size"+i+"="+size[i]).AppendLine("Back"+i+"="+side[i]);
    }
    static BitmapSource Artwork(int id){
        var v=new DrawingVisual();
        using(var dc=v.RenderOpen()){
            dc.PushTransform(new ScaleTransform(2,2));
            Action<string,string,double> shape=(path,ink,stroke)=>{
                var pen=new Pen(Brush("#FFFAEB"),stroke){LineJoin=PenLineJoin.Round};
                dc.DrawGeometry(Brush(ink),stroke>0?pen:null,Geometry.Parse(path));
            };
            if(id==0){
                var pen=new Pen(Brush("#91A9B3"),4);
                dc.DrawEllipse(null,pen,new Point(32,32),21,21);dc.DrawLine(pen,new Point(17,47),new Point(47,17));
            }else if(id==1){
                shape("M6,17H13V10H26V17H38V10H51V17H58V34H51V41H44V48H38V55H26V48H20V41H13V34H6Z","#D6304A",5);
                shape("M11,20H17V14H23V20H41V14H48V20H53V32H46V38H39V44H25V38H18V32H11Z","#FF6261",0);
                shape("M16 21H23V27H16Z","#FFF4DE",0);
            }else if(id==2){
                dc.DrawEllipse(Brush("#5471DE"),new Pen(Brush("#FFF6E2"),4),new Point(32,32),20,20);
                shape("M14 29Q21 7 41 17 Q39 27 14 29Z","#91CFFF",0);
                dc.PushTransform(new RotateTransform(-27,32,32));
                shape("M5 29 Q0 44 32 43 Q64 43 59 29 Q55 36 32 36 Q9 36 5 29Z","#FFAF3B",3);dc.Pop();
                shape("M46 5L48 11L54 13L48 15L46 21L44 15L38 13L44 11Z","#FFFCDA",1);
            }else if(id==3){
                shape("M33 6H51L38 25H51L20 58L26 36H13Z","#FF9325",5);
                shape("M34 8H47L31 29H43L25 47L30 33H18Z","#FFE464",0);
            }else if(id==4){
                shape("M8 53V20H14V13H21V7H43V13H50V20H56V53H46V46H39V53H25V46H18V53Z","#30BCC7",4);
                shape("M16 21H28V37H16Z M36 21H48V37H36Z","#FFFCEB",0);
                shape("M21 26H28V34H21Z M41 26H48V34H41Z","#122D40",0);
            }else{
                shape("M30,54 Q30 41 25 35 Q10 36 6 16 Q25 14 30 28 L33 31 Q33 8 57 7 Q57 32 38 34 L35 54Z","#27985C",5);
                shape("M36 30Q39 13 54 11 Q46 17 36 30Z M10 19Q23 19 26 31Z","#B6EC6E",0);
                shape("M18 55Q30 42 46 55Z","#FFA635",3);
            }
            dc.Pop();
        }
        var bmp=new RenderTargetBitmap(128,128,96,96,PixelFormats.Pbgra32);bmp.Render(v);bmp.Freeze();return bmp;
    }
    static Material Finish(Brush diffuse,double shine){
        var g=new MaterialGroup();g.Children.Add(new DiffuseMaterial(diffuse));
        if(shine>0)g.Children.Add(new SpecularMaterial(new SolidColorBrush(Color.FromScRgb(1,(float)shine,(float)shine,(float)shine)),32));
        return g;
    }
    static ImageBrush Surface(BitmapSource b,bool tile){
        return new ImageBrush(b){ViewportUnits=BrushMappingMode.Absolute,Viewport=new Rect(0,0,1,1),TileMode=tile?TileMode.Tile:TileMode.None,Stretch=Stretch.Fill};
    }
    static GeometryModel3D Both(MeshGeometry3D mesh,Material mat){
        return new GeometryModel3D(mesh,mat){BackMaterial=mat};
    }
    void ReadModel(BinaryReader r,int h){
        int n=r.ReadInt32(),count=r.ReadInt32(),parts=r.ReadInt32();
        if(n!=(h==0?3038:1510)||count!=(h==0?8322:4419)||parts!=(h==0?11:4))throw new InvalidDataException();
        var p=new Point3DCollection();var normals=new Vector3DCollection();var uv=new PointCollection();
        for(int j=0;j<n;j++){
            var pos=new Point3D(r.ReadSingle(),r.ReadSingle(),r.ReadSingle());
            if(h==1 && ((j>=467&&j<979)||(j>=1024&&j<1223))){
                double sign=Math.Sign(pos.X),dx=pos.X-sign*.5,dy=pos.Y-.52;
                pos.X=sign*.62+.98*dx-sign*.199*dy;
                pos.Y=.48+sign*.199*dx+.98*dy;
            }
            p.Add(pos);
            r.ReadUInt32();double z=r.ReadByte(),y=r.ReadByte(),x=r.ReadByte();r.ReadByte();
            var normal=new Vector3D(x-127.5,y-127.5,z-127.5);normal.Normalize();normals.Add(normal);
            uv.Add(new Point(r.ReadSingle(),r.ReadSingle()));r.ReadBytes(32);
        }
        p.Freeze();normals.Freeze();uv.Freeze();
        var index=new int[count];for(int j=0;j<count;j++)index[j]=r.ReadUInt16();
        var model=new Model3DGroup();
        for(int i=0;i<parts;i++){
            int start=r.ReadInt32(),len=r.ReadInt32(),id=r.ReadInt32();
            if(id==-1)continue;
            Material mat;
            if(id!=0&&id!=1){
                int width=r.ReadInt32(),height=r.ReadInt32();
                if(width<=0||height<=0||width>512||height>512)throw new InvalidDataException();
                var bmp=BitmapSource.Create(width,height,96,96,PixelFormats.Bgr32,null,r.ReadBytes(width*height*4),width*4);
                bmp.Freeze();mat=Finish(Surface(bmp,true),.055);
                if(i==10){
                    var glass=new RadialGradientBrush{MappingMode=BrushMappingMode.Absolute,GradientOrigin=new Point(.37,.26),Center=new Point(.5,.5),RadiusX=.51,RadiusY=.51};
                    glass.GradientStops.Add(new GradientStop(Color.FromRgb(232,243,255),0));
                    glass.GradientStops.Add(new GradientStop(Color.FromRgb(160,202,218),.11));
                    glass.GradientStops.Add(new GradientStop(Color.FromRgb(28,50,62),.13));
                    glass.GradientStops.Add(new GradientStop(Color.FromRgb(4,11,19),.63));
                    glass.GradientStops.Add(new GradientStop(Color.FromRgb(38,58,72),.85));
                    glass.GradientStops.Add(new GradientStop(Color.FromRgb(11,19,25),1));
                    mat=Finish(glass,.38);
                }
            }else mat=Finish(Brush(id==0?"#E8F1F7":"#081727"),id==0?.25:.12);
            var geo=new MeshGeometry3D{Positions=p,Normals=normals,TextureCoordinates=uv};
            if(h==0&&i==10){
                var eyes=uv.Clone();
                for(int j=3024;j<3038;j++)eyes[j]=new Point(.5+(Math.Abs(p[j].X)-.165)/.245,.5-(p[j].Y-1.714)/.245);
                geo.TextureCoordinates=eyes;
            }
            for(int j=start;j<start+len;j++)geo.TriangleIndices.Add(index[j]);
            if((h==1&&i==0)||(h==0&&i==1))shellMesh[h]=geo;
            model.Children.Add(Both(geo,mat));
        }
        if(h==1){
            // Place the luminous eye patches on the curved faceplate.
            for(int s=-1;s<=1;s+=2){
                var eye=new MeshGeometry3D();
                for(int j=0;j<=40;j++){
                    double a=j*Math.PI/20,x=s*.199+.082*Math.Cos(a),y=1.132+.126*Math.Sin(a);
                    eye.Positions.Add(new Point3D(x,y,.65-.78*x*x-.85*(y-1.10)*(y-1.10)));
                    if(j>1){eye.TriangleIndices.Add(0);eye.TriangleIndices.Add(j-1);eye.TriangleIndices.Add(j);}
                }
                var m=new MaterialGroup();m.Children.Add(new DiffuseMaterial(Brush("#04245A")));m.Children.Add(new EmissiveMaterial(Brush("#1068EB")));
                model.Children.Add(Both(eye,m));
            }
        }
        model.Freeze();robots[h]=model;
    }
    void SetupWorkshop(){
        var scene=C<Viewport3D>("Scene");
        var lights=new Model3DGroup();
        lights.Children.Add(new AmbientLight(Color.FromRgb(145,153,165)));
        lights.Children.Add(new DirectionalLight(Color.FromRgb(225,216,205),new Vector3D(.45,-.7,-.75)));
        lights.Children.Add(new DirectionalLight(Color.FromRgb(143,199,230),new Vector3D(-.8,-.2,.7)));
        scene.Children.Add(new ModelVisual3D{Content=lights});scene.Children.Add(unit);
        for(int j=0;j<7;j++){
            int k=j;if(j<6)art[k]=Artwork(k);
            var b=decals[k]=new Button{Margin=new Thickness(3,2,3,2),Padding=new Thickness(4),ToolTip=Ui.T(labels[k]),Content=new Image{Source=art[k],Height=35,Width=35}};
            AutomationProperties.SetName(b,Ui.T(labels[k]));w.RegisterName("Decal"+j,b);
            b.Click+=(s,e)=>{if(k==6&&customArt[hero]==null){Import();return;}if(k!=0)FaceSticker();sticker[hero]=k;UpdateUnit();Changed();};
            C<System.Windows.Controls.Primitives.UniformGrid>("Stickers").Children.Add(b);
        }
        C<Button>("Import").Click+=(s,e)=>Import();
                try{LoadModels();}catch(Exception ex){Console.WriteLine(ex);C<TextBlock>("Unavailable").Text=Ui.T("Модель недоступна\nПроверьте файлы игры");C<Grid>("Orbit").ToolTip=ex.Message;}
        for(int j=0;j<2;j++){
            int k=j;
            C<RadioButton>("Unit"+k).Checked+=(s,e)=>{if(loading)return;hero=k;ResetView();UpdateUnit();Changed();};
            C<RadioButton>(k==0?"Front":"Back").Checked+=(s,e)=>{if(loading)return;side[hero]=k;ResetView();UpdateUnit();Changed();};
        }
        C<Slider>("Scale").ValueChanged+=(s,e)=>{if(!loading){size[hero]=(int)e.NewValue;UpdateUnit();Changed();}};
        var pad=C<Grid>("Orbit");
        pad.MouseLeftButtonDown+=(s,e)=>{if(e.ClickCount==2){ResetView();return;}lastMouse=e.GetPosition(pad);pad.Focus();pad.CaptureMouse();};
        pad.MouseMove+=(s,e)=>{if(pad.IsMouseCaptured){Point now=e.GetPosition(pad);yaw-=(now.X-lastMouse.X)*.85;pitch+=(now.Y-lastMouse.Y)*.55;lastMouse=now;View();}};
        pad.MouseLeftButtonUp+=(s,e)=>pad.ReleaseMouseCapture();
        pad.MouseWheel+=(s,e)=>{zoom*=Math.Pow(1.15,e.Delta/120.0);View();};
        pad.KeyDown+=(s,e)=>{if(e.Key==Key.Left||e.Key==Key.Right){yaw+=e.Key==Key.Left?15:-15;View();}if(e.Key==Key.Home)ResetView();};
        C<Button>("ZoomIn").Click+=(s,e)=>{zoom*=1.25;View();};
        C<Button>("ZoomOut").Click+=(s,e)=>{zoom/=1.25;View();};
        C<Button>("Home").Click+=(s,e)=>ResetView();
        ResetView();UpdateUnit();
    }
    void FaceSticker(){
        if(Math.Cos((yaw-side[hero]*180)*Math.PI/180)<.45)ResetView();
    }
    void ResetView(){yaw=side[hero]*180+(hero==0?21:12);pitch=hero==0?10:5;zoom=1;View();}
    void View(){
        pitch=Math.Max(-55,Math.Min(65,pitch));zoom=Math.Max(.8,Math.Min(2.3,zoom));
        double a=yaw*Math.PI/180,b=pitch*Math.PI/180;
        Vector3D dir=new Vector3D(Math.Sin(a)*Math.Cos(b),Math.Sin(b),Math.Cos(a)*Math.Cos(b));
        double y=hero==0?.94:.4;
        y+=(CenterY()-y)*Math.Min(1,zoom-1);
        var center=new Point3D(0,y,0);double dist=(hero==0?6.45:8.15)/zoom;
        C<Viewport3D>("Scene").Camera=new PerspectiveCamera(center+dir*dist,-dir,new Vector3D(0,1,0),36);
    }
    double CenterY(){return hero==1?.14:(side[hero]==0?.647:.855);}
    void UpdateUnit(){
        loading=true;
        art[6]=customArt[hero];
        decals[6].Content=art[6]==null?(object)new TextBlock{Text="+",FontSize=26,Foreground=Brush("#83E2EE")} :new Image{Source=art[6],Width=35,Height=35};
        decals[6].ToolTip=art[6]==null?Ui.T("Загрузить PNG"):Ui.T("Свой PNG");
        
        int k=sticker[hero];bool rear=side[hero]==1;
        C<RadioButton>("Unit"+hero).IsChecked=true;C<RadioButton>(rear?"Back":"Front").IsChecked=true;
        C<Slider>("Scale").Value=size[hero];C<Slider>("Scale").IsEnabled=k!=0;C<Slider>("Scale").Opacity=k==0?.45:1;
        C<TextBlock>("StickerName").Text=Ui.T(labels[k])+(k==0?"":"  ·  "+size[hero]+" %");
        for(int j=0;j<7;j++){
            decals[j].BorderBrush=Brush(k==j?"#FFC04E":"#34464F");
            decals[j].Background=Brush(k==j?"#413322":"#19272E");
        }
        loading=false;
        if(robots[hero]==null)return;
        var group=new Model3DGroup();group.Children.Add(robots[hero]);
        if(k!=0){
            var body=shellMesh[hero];var geo=new MeshGeometry3D();
            double depth=rear?-1:1,span=(hero==1?.57:.41)*size[hero]/100;
            var t=body.TriangleIndices;
            for(int j=0;j<t.Count;j+=3){
                int begin=geo.Positions.Count;
                if(hero==1?(t[j]<223||t[j]>=467):(rear?(t[j]<614||t[j]>617):(t[j]<817||t[j]>819)))continue;
                if(depth*body.Positions[t[j]].Z<.23)continue;
                for(int m=0;m<3;m++){
                    var pt=body.Positions[t[j+m]];pt.Z+=depth*.004;
                    geo.Positions.Add(pt);geo.TriangleIndices.Add(begin+m);
                    geo.TextureCoordinates.Add(new Point(.5+depth*pt.X/span,.5+(CenterY()-pt.Y)/span));
                }
            }
            group.Children.Add(Both(geo,new DiffuseMaterial(Surface(art[k],false))));
        }
        unit.Content=group;
    }
}


