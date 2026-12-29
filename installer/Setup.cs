using System;
using System.IO;
using System.Linq;
using System.Collections.Generic;
using System.Reflection;
using System.Security.Cryptography;
using System.Diagnostics;
using System.Windows.Forms;
using Microsoft.Win32;

class Setup {
    const string Title = "MCC Spatial & Raytraced Audio 4.3.1";
    const string Bin = @"MCC\Binaries\Win64\";
    const string Miles = @"halo2\mss64.dll", Original = @"halo2\mss64_orig.dll";
    const string Stock = "CD133A07CF8F804B373B76CBEF02652E7FB71D75F603D4923C090DC2AED33142";
    static readonly string[] Names = { Bin+"winhttp.dll", Bin+"HaloCEAtmos.dll", Bin+"HaloXAudioAtmos.dll",
        Bin+"MCCRayAudio.dll", Bin+"phonon.dll",
        Bin+"H4AudioProbe.addon64", Bin+"HaloCEAudio.addon64", Miles, Original, @"halo2\mss64_tweaks.ini",
        Bin+"version.dll", Bin+"H2AStutterFix.ini", Bin+"MCCSpatialAudio.ini", Bin+"MCCAudioTuner.exe" };
    static string Hash(string path) {
        using (var sha=SHA256.Create())
        using (var f=File.OpenRead(path)) return BitConverter.ToString(sha.ComputeHash(f)).Replace("-","");
    }
    static void CheckPath(string path) {
        if ((File.Exists(path)||Directory.Exists(path)) && (File.GetAttributes(path)&FileAttributes.ReparsePoint)!=0)
            throw new IOException("Linked file or directory. Install manually.\n"+path);
    }
    static void Copy(string from,string to) {
        File.Copy(from,to,true);
        if(Hash(from)!=Hash(to)) throw new IOException("Copy verification failed for "+to);
    }
    static bool Ask(string message) {
        return MessageBox.Show(message,Title,MessageBoxButtons.YesNo,MessageBoxIcon.Question,
            MessageBoxDefaultButton.Button2)==DialogResult.Yes;
    }
    // Back up every affected path before the first game file changes. The disk log
    // only contains indexes into Names. Never accept arbitrary paths from a backup.
    static void Apply(bool restore,bool stutter,bool test) {
        if(!test && Process.GetProcessesByName("MCC-Win64-Shipping").Length>0)
            throw new IOException("Close MCC before installing or restoring.");
        if(!File.Exists(Bin+"MCC-Win64-Shipping.exe")) throw new IOException("Choose the game root containing MCC\\Binaries\\Win64.");
        foreach(string d in new[]{"MCC",@"MCC\Binaries",Bin,"halo2","MCC-Audio-Backups"}) CheckPath(d);
        var plan=new Dictionary<string,string>();
        var backup=Path.Combine("MCC-Audio-Backups","before-4.0");
        CheckPath(backup);
        if(restore) {
            var manifest=Path.Combine(backup,"files.txt");
            CheckPath(manifest);
            if(!File.Exists(manifest)) throw new IOException("No installation backup found.");
            foreach(string line in File.ReadAllLines(manifest)) {
                string[] fields=line.Split(' ');
                int i=int.Parse(fields[0]);
                string src=Path.Combine(backup,i+".bak");
                CheckPath(src);
                if(fields[1]=="-") src=null;
                else if(Hash(src)!=fields[1]) throw new IOException("Damaged backup for "+Names[i]);
                if(Names[i]==Original && src==null && File.Exists(Original) && Hash(Original)!=Stock)
                    throw new IOException("Original Miles library has changed. Restore manually.");
                plan.Add(Names[i],src);
            }
        } else {
            if(Directory.Exists(backup)) throw new IOException("This package already has a backup. Restore it before reinstalling.");
            foreach(string name in Names) {
                if(name.StartsWith("halo2") || name.EndsWith(".addon64")) continue;
                if(!stutter && (name.EndsWith("version.dll") || name.EndsWith("H2AStutterFix.ini"))) continue;
                if(name.EndsWith(".ini") && File.Exists(name)) continue;
                plan.Add(name,"embedded");
            }
            foreach(string name in Names.Where(n=>n.EndsWith(".addon64")))
                if(File.Exists(name)) plan.Add(name,null);
            if(File.Exists(Miles)||File.Exists(Original)||File.Exists(@"halo2\halo2.dll")) {
                if(File.Exists(Original)) {
                    if(Hash(Original)!=Stock) throw new IOException("Unrecognized mss64_orig.dll. Verify Halo 2 files or install manually.");
                } else {
                    if(!File.Exists(Miles)||Hash(Miles)!=Stock)
                        throw new IOException("Cannot verify the original Halo 2 Miles DLL. No changes made. Verify files or install manually.");
                    plan.Add(Original,Miles);
                }
                plan.Add(Miles,"embedded");
                if(!File.Exists(Names[7])) plan.Add(Names[7],"embedded");
            }
        }
        foreach(string path in plan.Keys) {
            CheckPath(path);
            if(Directory.Exists(path) || (File.Exists(path) && (File.GetAttributes(path)&FileAttributes.ReadOnly)!=0))
                throw new IOException("Path is not writable: "+path);
        }
        var list=plan.Select(p=>(p.Value==null?"Remove  ":File.Exists(p.Key)?"Replace  ":"Add  ")+p.Key);
        string preview=Directory.GetCurrentDirectory()+"\n\n"+String.Join("\n",list)+
            "\n\nExisting files will be backed up. Replacing another mod's DLL disables that mod. Continue?";
        if(!test && !Ask(preview)) return;
        string snapshot=restore ? backup+"-restore-"+Guid.NewGuid().ToString("N") : backup;
        Directory.CreateDirectory(snapshot);
        string manifestPath=Path.Combine(snapshot,"files.txt");
        var records=new List<string>();
        var changed=new List<string>();
        try {
            foreach(string target in plan.Keys) {
                int i=Array.IndexOf(Names,target);
                string dest=Path.Combine(snapshot,i+".bak");
                if(File.Exists(target)) Copy(target,dest);
                records.Add(i+" "+(File.Exists(dest)?Hash(dest):"-"));
            }
            File.WriteAllLines(manifestPath,records);
            foreach(var action in plan.OrderBy(p=>p.Key==Original && !restore?0:1)) {
                string path=action.Key;
#if TEST
                if(changed.Count==3 && Environment.GetEnvironmentVariable("MCC_TEST_FAIL")=="1")
                    throw new IOException("Simulated interruption");
#endif
                changed.Add(path);
                if(action.Value==null) File.Delete(path);
                else if(action.Value=="embedded") {
                    using(var data=Assembly.GetExecutingAssembly().GetManifestResourceStream(Path.GetFileName(path))) {
                        if(data==null) throw new IOException("Missing payload for "+path);
                        using(var file=File.Create(path)) data.CopyTo(file);
                        data.Position=0;
                        using(var sha=SHA256.Create())
                            if(Hash(path)!=BitConverter.ToString(sha.ComputeHash(data)).Replace("-",""))
                                throw new IOException("Verification failed for "+path);
                    }
                } else Copy(action.Value,path);
            }
            if(restore) Directory.Move(backup,backup+"-restored-"+Guid.NewGuid().ToString("N"));
        } catch(Exception error) {
            try {
                changed.Reverse();
                foreach(string target in changed) {
                    string old=Path.Combine(snapshot,Array.IndexOf(Names,target)+".bak");
                    if(File.Exists(old)) Copy(old,target);
                    else File.Delete(target);
                }
                Directory.Move(snapshot,snapshot+"-failed-"+Guid.NewGuid().ToString("N"));
            } catch(Exception rollback) {
                throw new IOException(error.Message+"\nCheck the backup in "+snapshot+"\n"+rollback.Message);
            }
            throw;
        }
        if(!test) MessageBox.Show(restore?"Previous files restored.":"Installation verified. Use offline campaign with anti-cheat disabled.\nBackups are in MCC-Audio-Backups.",Title);
    }
    [STAThread] static int Main(string[] args) {
        try {
#if TEST
            Directory.SetCurrentDirectory(args[0]);
            Apply(args[1]=="restore",args[1]=="all",true);
#else
            Application.EnableVisualStyles();
            using(var picker=new FolderBrowserDialog()) {
                picker.Description="Select the Halo The Master Chief Collection folder, above MCC and halo2.";
                picker.ShowNewFolderButton=false;
                var loc=Registry.GetValue(@"HKEY_LOCAL_MACHINE\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\Steam App 976730","InstallLocation",null) as string;
                if(Directory.Exists(loc)) picker.SelectedPath=loc;
                if(picker.ShowDialog()!=DialogResult.OK) return 0;
                Directory.SetCurrentDirectory(picker.SelectedPath);
            }
            bool restore=Directory.Exists(@"MCC-Audio-Backups\before-3.12");
            if(restore && !Ask("Restore the files saved before installing this package? Current files will also be backed up.")) return 0;
            bool stutter=!restore && File.Exists(Miles) && Ask("Include the optional Halo 2 stutter fix? It installs version.dll. Choose No to leave that file untouched.");
            Apply(restore,stutter,false);
#endif
            return 0;
        } catch(Exception ex) {
#if TEST
            Console.Error.WriteLine(ex.Message);
#else
            MessageBox.Show(ex.Message,Title,MessageBoxButtons.OK,MessageBoxIcon.Error);
#endif
            return 1;
        }
    }
}
