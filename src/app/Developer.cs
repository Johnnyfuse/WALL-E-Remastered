using System;
using System.IO;
using System.Linq;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Globalization;
partial class Launcher {
    static readonly string[] Categories={"Все разделы","Земля","Аксиома","Бонусные уровни","Головоломки","Арены"};
    Route current;
    bool editingRoute;
    bool DeveloperOpen {get{return C<Grid>("DevPanel").Visibility==Visibility.Visible;}}
    ComboBox Field(string key){return C<ComboBox>("Dev"+key);}
    void DevToggle(){
        bool open=!DeveloperOpen;
        C<Grid>("HomePanel").Visibility=open?Visibility.Collapsed:Visibility.Visible;
        C<Grid>("DevPanel").Visibility=open?Visibility.Visible:Visibility.Collapsed;
        C<Button>("DevSwitch").Content=open?Ui.T("‹   Назад к настройкам"):Ui.T("‹/›   Разработчик");
        if(open){C<TextBox>("DevSearch").Focus();C<TextBox>("DevSearch").SelectAll();}
        else C<Button>("DevSwitch").Focus();
        Refresh();
    }
    void DeveloperSetup(){
        C<Button>("DevSwitch").Click+=(s,e)=>DevToggle();
        C<Button>("DevClear").Click+=(s,e)=>{C<TextBox>("DevSearch").Clear();C<TextBox>("DevSearch").Focus();};
        C<Button>("DevReset").Click+=(s,e)=>DevSelect(current);
        C<Button>("DevStart").Click+=(s,e)=>{
            if(current==null||!C<Button>("Play").IsEnabled)return;
            int h=Field("Actor").SelectedIndex,life=Field("Health").SelectedIndex,laser=Field("Laser").SelectedIndex;
            if(h<0||life<0||laser<0)return;
            if(h>0&&Route.Actors[h]!=current.Actor&&MessageBox.Show(w,
                Ui.T("Уровень рассчитан на другую модель. Возможны ошибки анимации, недоступные задания или выход из игры. Запустить с выбранным героем?"),
                Ui.T("Экспериментальная замена"),MessageBoxButton.YesNo,MessageBoxImage.Warning,MessageBoxResult.No)!=MessageBoxResult.Yes)return;
            string launch=String.Join(".",new[]{current.Id,h,life*5,laser,C<CheckBox>("DevSkip").IsChecked==true?1:0}.Select(x=>x.ToString(CultureInfo.InvariantCulture)));
            Run(false,launch);
        };
        Field("Category").ItemsSource=Categories.Select(Ui.T).ToArray();Field("Category").SelectedIndex=0;
        Field("Category").SelectionChanged+=(s,e)=>{if(!editingRoute)FilterRoutes();};
        C<TextBox>("DevSearch").TextChanged+=(s,e)=>{if(!editingRoute)FilterRoutes();};
        C<TextBox>("DevSearch").PreviewKeyDown+=(s,e)=>{
            if(e.Key==Key.Down&&current!=null){var l=C<ListBox>("DevList");l.Focus();var row=l.SelectedItem as ListBoxItem;if(row!=null)row.Focus();e.Handled=true;}
        };
        C<ListBox>("DevList").SelectionChanged+=(s,e)=>{
            if(editingRoute)return;
            var item=C<ListBox>("DevList").SelectedItem as ListBoxItem;
            DevSelect(item==null?null:(Route)item.Tag);
        };
        foreach(string k in new[]{"Actor","Health","Laser"})Field(k).SelectionChanged+=(s,e)=>RouteNote();
        C<CheckBox>("DevSkip").Checked+=(s,e)=>RouteNote();
        C<CheckBox>("DevSkip").Unchecked+=(s,e)=>RouteNote();
        FilterRoutes();
    }
    void LocalizeRoutes(){
        var selected=current;
        int actor=Field("Actor").SelectedIndex,health=Field("Health").SelectedIndex,laser=Field("Laser").SelectedIndex;
        bool? skip=C<CheckBox>("DevSkip").IsChecked;
        editingRoute=true;
        ReplaceChoices(Field("Category"),Categories.Select(Ui.T).ToArray());
        editingRoute=false;
        FilterRoutes();
        if(current==null||selected!=current)return;
        editingRoute=true;
        Field("Actor").SelectedIndex=actor;
        Field("Health").SelectedIndex=health;
        Field("Laser").SelectedIndex=laser;
        C<CheckBox>("DevSkip").IsChecked=skip;
        editingRoute=false;
        RouteNote();
    }

    void FilterRoutes(){
        string text=C<TextBox>("DevSearch").Text.Trim();
        C<TextBlock>("DevPlaceholder").Visibility=text.Length==0?Visibility.Visible:Visibility.Collapsed;
        C<Button>("DevClear").Visibility=text.Length==0?Visibility.Hidden:Visibility.Visible;
        var list=C<ListBox>("DevList");int cat=Field("Category").SelectedIndex;
        editingRoute=true;list.Items.Clear();int selected=0;
        foreach(var r in Route.All){
            if(cat>0&&cat!=r.Category)continue;
            string index=Ui.En(r.Title)+" "+Ui.En(Categories[r.Category])+" "+r.Title+" "+r.Code+" "+r.Chapter+" "+r.Level+" "+r.Missions+" "+Route.SearchNames(r.Actor)+" "+r.Actor+" "+Categories[r.Category];
            if(index.IndexOf(text,StringComparison.OrdinalIgnoreCase)<0)continue;
            if(r==current)selected=list.Items.Count;
            var line=new DockPanel();
            var code=new TextBlock{Text=r.Code,FontSize=13,FontFamily=new FontFamily("Consolas"),Foreground=Brush("#8DD3DD"),VerticalAlignment=VerticalAlignment.Center,Margin=new Thickness(8,0,0,0)};
            DockPanel.SetDock(code,Dock.Right);line.Children.Add(code);
            line.Children.Add(new TextBlock{Text=Ui.T(r.Title),FontSize=15,Foreground=Brush("#E4EDF0"),TextTrimming=TextTrimming.CharacterEllipsis});
            list.Items.Add(new ListBoxItem{Content=line,Tag=r,ToolTip=Ui.T(r.Title)+"   /   "+r.Code+"\n"+(r.Chapter==""?r.Level:r.Chapter)});
        }
        int count=list.Items.Count;
        C<TextBlock>("DevCount").Text=count+" / "+Route.All.Length;
        C<TextBlock>("DevEmpty").Visibility=count==0?Visibility.Visible:Visibility.Collapsed;
        editingRoute=false;
        if(count==0)DevSelect(null);
        else {list.SelectedIndex=selected;list.ScrollIntoView(list.SelectedItem);}
    }
    void DevSelect(Route r){
        current=r;
        C<Grid>("DevDetails").Visibility=r==null?Visibility.Hidden:Visibility.Visible;
        if(r==null)return;
        editingRoute=true;
        C<TextBlock>("DevCode").Text=Ui.T(Categories[r.Category]).ToUpperInvariant()+"   /   "+r.Code;
        C<TextBlock>("DevName").Text=Ui.T(r.Title);
        C<TextBlock>("DevFirstLabel").Text=r.Chapter!=""?Ui.T("СТАРТОВАЯ МИССИЯ"):Ui.T("РЕЖИМ");
        C<TextBlock>("DevFirst").Text=r.Chapter!=""?r.First:r.Category==4?Ui.T("Головоломка"):r.Category==5?Ui.T("Тест карты"):Ui.T("Прямой запуск");
        C<TextBlock>("DevLastLabel").Text=r.End!=""?Ui.T("ЗАВЕРШЕНИЕ"):Ui.T("КАРТА");
        C<TextBlock>("DevLast").Text=r.End!=""?r.End:r.Map;
        C<TextBlock>("DevLast").ToolTip=r.Missions.Replace(", ","\n");
        var heroBox=Field("Actor");heroBox.Items.Clear();
        for(int i=0;i<Route.Actors.Length;i++){
            bool enabled=i==0||r.Allow(Route.Actors[i]);
            string label=i==0?Ui.T("По сценарию · ")+Route.Name(r.Actor):Ui.T(Route.Names[i]);
            heroBox.Items.Add(new ComboBoxItem{Content=label,IsEnabled=enabled,ToolTip=enabled?Route.Actors[i]:Ui.T("Несовместимо с этой картой")});
        }
        var hp=Field("Health");hp.Items.Clear();hp.Items.Add(r.Code=="TU_EARTH"?Ui.T("По сценарию · 50 %"):Ui.T("По сценарию"));
        for(int i=5;i<=100;i+=5)hp.Items.Add(i+" %");
        var laser=Field("Laser");laser.Items.Clear();laser.Items.Add(r.Code=="TU_EARTH"?Ui.T("По сценарию · выключен"):Ui.T("По сценарию"));laser.Items.Add(Ui.T("Отключить"));
        for(int i=0;i<=100;i+=10)laser.Items.Add(Ui.T("Включить · ")+i+" %");
        foreach(var f in new[]{heroBox,hp,laser}){f.SelectedIndex=0;}
        C<CheckBox>("DevSkip").IsChecked=false;
        editingRoute=false;RouteNote();Refresh();
    }
    void RouteNote(){
        if(editingRoute||current==null)return;
        int a=Field("Actor").SelectedIndex;
        bool different=a>0&&Route.Actors[a]!=current.Actor;
        bool changed=a>0||Field("Health").SelectedIndex>0||Field("Laser").SelectedIndex>0||C<CheckBox>("DevSkip").IsChecked==true;
        var mode=C<TextBlock>("DevMode");mode.Text=changed?Ui.T("Свои условия"):Ui.T("Штатные условия");mode.Foreground=Brush(changed?"#FFBF50":"#8CD8BF");
        var note=C<TextBlock>("DevNote");
        note.Foreground=Brush(different?"#FFCF80":"#B9D5E0");
        note.Text=different?Ui.T("Экспериментальная замена. Возможны вылет при загрузке или недоступные задания."):
            current.Category==5?Ui.T("Одиночный тест арены. Специальные правила матча и второй игрок могут быть недоступны."):
            current.Category==4?Ui.T("В испытании доступна замена героя. Здоровье и заряд могут не отображаться в мини-игре."):
            Ui.T("Условия действуют до выхода из игры. Сценарий может изменить здоровье и доступ к лазеру.");
    }
}
