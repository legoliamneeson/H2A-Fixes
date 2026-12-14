"""Run with a path to the local stock Miles DLL. Never modifies the game."""
from pathlib import Path
import os, sys, tempfile, subprocess
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from package_mcc import build, files, root, win

stock=Path(sys.argv[1]).read_bytes()
with tempfile.TemporaryDirectory() as folder:
    exe=Path(folder)/'test.exe'
    build(exe,True)
    for case in ['fresh','upgrade','partial','bad','bad-original','rollback','changed','damaged-backup']:
        game=Path(folder)/case
        binary=game/win
        binary.mkdir(parents=True)
        (binary/'MCC-Win64-Shipping.exe').touch()
        miles=game/'halo2/mss64.dll'
        original=miles.with_name('mss64_orig.dll')
        if case!='partial':
            miles.parent.mkdir()
            miles.write_bytes(stock if case!='bad' else b'unknown proxy')
        if case in ('upgrade','bad-original'):
            miles.write_bytes(b'previous proxy')
            original.write_bytes(stock if case=='upgrade' else b'wrong')
            miles.with_name('mss64_tweaks.ini').write_bytes(b'custom')
            (binary/'H4AudioProbe.addon64').write_bytes(b'old')
            (binary/'HaloCEAudio.addon64').write_bytes(b'probe')
            (binary/'H2AStutterFix.ini').write_bytes(b'custom')
        (binary/'winhttp.dll').write_bytes(b'other loader')
        (binary/'version.dll').write_bytes(b'previous')
        def state():
            return {p.relative_to(game):p.read_bytes() for p in game.rglob('*') if p.is_file() and 'MCC-Audio-Backups' not in p.parts}
        def run(action,success=True):
            env=dict(os.environ,MCC_TEST_FAIL=str(int(case=='rollback')))
            result=subprocess.run([exe,game,action],env=env,capture_output=True)
            assert (result.returncode==0)==success,(case,result.stderr)
            if case=='rollback': assert b'Simulated interruption' in result.stderr
        before=state()
        fail=case in ('bad','bad-original','rollback')
        run('audio' if case=='partial' else 'all',not fail)
        if not fail:
            if case!='partial': assert original.read_bytes()==stock
            for name,source in files.items():
                if '/' not in name: continue
                if case=='partial' and ('halo2/' in name or name.endswith(('version.dll','H2AStutterFix.ini'))): continue
                expected=b'custom' if case=='upgrade' and name.endswith('.ini') else (root/source).read_bytes()
                assert (game/name).read_bytes()==expected,name
            assert not list(binary.glob('*.addon64'))
            if case=='partial': assert (binary/'version.dll').read_bytes()==b'previous'
            if case=='changed': (binary/'HaloCEAtmos.dll').write_bytes(b'user change')
            if case=='damaged-backup':
                (game/'MCC-Audio-Backups/before-3.12/0.bak').write_bytes(b'broken')
                installed=state()
                run('restore',False)
                assert installed==state()
                print(case,'passed')
                continue
            run('restore')
        assert before==state(),case
        print(case,'passed')
