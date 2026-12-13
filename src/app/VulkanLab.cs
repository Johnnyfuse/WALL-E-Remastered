using System;
using System.IO;
using System.Diagnostics;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;

partial class Launcher {
    Process labProcess;
    bool labCancelled;
    void SetupLab(){
        var size=C<ComboBox>("LabSize");
        foreach(var label in new[]{"720p","1080p","1440p","2160p"})size.Items.Add(label);
        size.SelectedIndex=2;
        C<Button>("LabRun").Click+=(s,e)=>RunLab();
        w.Closed+=(s,e)=>CancelLab();
    }
    void CancelLab(){
        if(labProcess==null)return;
        labCancelled=true;
        try{if(!labProcess.HasExited)labProcess.Kill();}catch(InvalidOperationException){}catch(System.ComponentModel.Win32Exception){}
    }
    async void RunLab(){
        if(labProcess!=null){CancelLab();return;}
        if(waiting||buildingTextures||GameRunning()||Pending())return;
        string folder=Path.Combine(Path.GetDirectoryName(settings),"VulkanLab");
        string run=Path.Combine(folder,DateTime.Now.ToString("yyyyMMdd-HHmmss")+"-"+Guid.NewGuid().ToString("N").Substring(0,8));
        string exe=Path.Combine(work,"VulkanLab.exe");
        int height=new[]{720,1080,1440,2160}[C<ComboBox>("LabSize").SelectedIndex];
        try{
            Mod.Verify(exe,Mod.LabHash);
            Directory.CreateDirectory(folder);
            labCancelled=false;
            var info=new ProcessStartInfo(exe,"--height "+height+" --out \""+run+"\""){
                UseShellExecute=false,CreateNoWindow=true,WorkingDirectory=work
            };
            labProcess=Process.Start(info);
            var proc=labProcess;
            warning=true;
            Refresh();
            Status("Тест Vulkan · 4 сцены · "+height+"p. Результаты откроются в браузере.",false);
            await Task.Run(()=>proc.WaitForExit());
            if(closed)return;
            if(labCancelled){Status("Тест остановлен.",false);return;}
            string report=Path.Combine(run,"index.html");
            if(proc.ExitCode!=0||!File.Exists(report)){
                Status("Тест не завершён. Проверьте поддержку Vulkan, драйвер и свободное место.",true);
                return;
            }
            Status("Тест завершён. Отчёт сохранён в "+run,false);
            try{Process.Start(new ProcessStartInfo(report){UseShellExecute=true});}
            catch{Status("Откройте отчёт вручную в "+run,true);}
        }catch(Exception ex){warning=true;if(!closed)Status("Тест Vulkan. "+ex.Message,true);}
        finally{
            if(labProcess!=null)labProcess.Dispose();
            labProcess=null;
            if(!closed)Refresh();
        }
    }
}
