"""Build an embedded Windows installer and a manual MCC install ZIP."""
from pathlib import Path
import os, sys, subprocess, zipfile

root = Path(__file__).resolve().parent
win = 'MCC/Binaries/Win64/'
files = {
    'INSTALL.txt': 'INSTALL.txt',
    'MinHook-LICENSE.txt': 'MinHook-LICENSE.txt',
    'H2AStutterFix-README.txt': 'stutter/README.txt',
    'halo2/mss64.dll': 'spatial-v3/mss64.dll',
    'halo2/mss64_tweaks.ini': 'spatial-v3/mss64_tweaks.ini',
    win + 'version.dll': 'stutter/version.dll',
    win + 'H2AStutterFix.ini': 'stutter/H2AStutterFix.ini',
    win + 'winhttp.dll': 'halo4-atmos/winhttp.dll',
    win + 'HaloCEAtmos.dll': 'halo-ce/HaloCEAtmos.dll',
    win + 'HaloXAudioAtmos.dll': 'halo-xaudio/HaloXAudioAtmos.dll',
    win + 'MCCRayAudio.dll': 'ray-audio/MCCRayAudio.dll',
    win + 'MCCAudioTuner.exe': 'ray-audio/MCCAudioTuner.exe',
    win + 'phonon.dll': 'ray-audio/phonon.dll',
    win + 'MCCSpatialAudio.ini': 'MCCSpatialAudio.ini',
}

def build(output, test=False):
    compiler = Path(os.environ['WINDIR'])/'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
    args = [compiler, '/nologo', '/optimize+', '/platform:x64', '/out:'+str(output),
            '/r:System.Windows.Forms.dll','/r:System.Drawing.dll']
    args.extend(['/define:TEST','/target:exe'] if test else ['/target:winexe'])
    for name, src in files.items():
        args.append('/resource:'+str(root/src)+','+Path(name).name)
    subprocess.run([*args,root/'installer/Setup.cs'],check=True)

if __name__=='__main__':
    output=Path(sys.argv[1]).resolve()
    setup=output.with_name('MCC-Spatial-Setup-v4.3.1.exe')
    build(setup)
    with zipfile.ZipFile(output,'x',zipfile.ZIP_DEFLATED) as z:
        z.write(setup,setup.name)
        for name,src in files.items():
            z.write(root/src,('Manual/' if '/' in name else '')+name)
    with zipfile.ZipFile(output) as z:
        assert z.testzip() is None and len(z.namelist())==len(files)+1
        assert z.read(setup.name)==setup.read_bytes()
        for name,src in files.items():
            assert z.read(('Manual/' if '/' in name else '')+name)==(root/src).read_bytes()
    print('Verified',output)
