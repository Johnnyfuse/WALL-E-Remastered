using System;
using System.IO;
using System.Diagnostics;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Threading;

partial class Launcher {
    const long TextureBytes=8147917840L;
    bool buildingTextures;
    string PackPath {get{return Path.Combine(work,"Textures4.bin");}}
    static bool ValidPack(string path){
        if(!File.Exists(path))return false;
        Mod.Plain(path);
        using(var f=File.OpenRead(path))using(var r=new BinaryReader(f))
            return f.Length==TextureBytes&&System.Text.Encoding.ASCII.GetString(r.ReadBytes(14))=="WALLE-RGB4-023";
    }
    static void BuildTextures(string folder,string partial){
        string source=Path.Combine(folder,"surfaces.bin");
        Mod.Verify(source,Mod.BankHash);
        if(new DriveInfo(Path.GetPathRoot(folder)).AvailableFreeSpace<TextureBytes+67108864L)
            throw new IOException("Недостаточно места. Освободи 7,7 ГиБ на диске с игрой.");
        string temp=Path.Combine(Path.GetTempPath(),"Walle-"+Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(temp);
        string exe=Path.Combine(temp,"TextureBuilder.exe");
        try{
            using(var s=Mod.Resource("textureBuilder"))using(var f=new FileStream(exe,FileMode.CreateNew,FileAccess.Write))s.CopyTo(f);
            using(var p=Process.Start(new ProcessStartInfo(exe,"\""+source+"\" \""+partial+"\""){
                WorkingDirectory=temp,UseShellExecute=false,CreateNoWindow=true})){
                p.WaitForExit();
                if(p.ExitCode!=0||!ValidPack(partial))throw new IOException("Ошибка сборки пакета ×4 ("+p.ExitCode+"). Динамический режим доступен.");
            }
        }finally{File.Delete(exe);Directory.Delete(temp);}
    }
    void PackLabel(){
        C<Button>("TextureInstall").Content=File.Exists(PackPath)?"Удалить пакет ×4":"Установить пакет ×4";
    }
    void TextureSetup(){
        PackLabel();
        C<Button>("TextureInstall").Click+=async(s,e)=>{
            if(waiting||buildingTextures||GameRunning()||Pending())return;
            bool remove=File.Exists(PackPath);
            string prompt=remove?"Удалить локальный пакет ×4 и освободить 7,6 ГиБ? Текстуры продолжат создаваться по мере загрузки.":
                "Собрать 4 131 текстуру ×4 из файлов игры и материалов из комплекта мода? Нужно 7,7 ГиБ свободного места. Масштаб переключится на ×4. Интернет не требуется.";
            if(MessageBox.Show(w,prompt,"Пакет текстур",MessageBoxButton.YesNo,MessageBoxImage.Question)!=MessageBoxResult.Yes)return;
            string partial=PackPath+"."+Guid.NewGuid().ToString("N")+".tmp";
            var timer=new DispatcherTimer{Interval=TimeSpan.FromMilliseconds(500)};
            timer.Tick+=(o,t)=>{
                try{
                    long done=new FileInfo(partial).Length;
                    Status("Создаём текстуры ×4   ·   "+Math.Min(99,100*done/TextureBytes)+" %",false);
                }catch(IOException){}
            };
            try{
                if(GameRunning()||Pending())return;
                buildingTextures=true;warning=false;
                C<Grid>("HomePanel").IsEnabled=C<Button>("DevSwitch").IsEnabled=C<Button>("GameSwitch").IsEnabled=C<Button>("Quit").IsEnabled=false;
                if(remove){
                    if(!ValidPack(PackPath))throw new IOException("Файл пакета не распознан. Удаление отменено.");
                    File.Delete(PackPath);
                }else{
                    Status("Проверяем локальные материалы…",false);timer.Start();
                    await Task.Run(()=>BuildTextures(work,partial));
                    File.Move(partial,PackPath);
                    C<ComboBox>("TextureScale").SelectedIndex=3;
                }
                PackLabel();
            }catch(Exception ex){warning=true;Status(ex.Message,true);}
            finally{
                timer.Stop();buildingTextures=false;
                try{File.Delete(partial);}catch(IOException){}catch(UnauthorizedAccessException){}
                C<Grid>("HomePanel").IsEnabled=C<Button>("DevSwitch").IsEnabled=C<Button>("Quit").IsEnabled=true;
                Refresh();
            }
        };
    }
}
