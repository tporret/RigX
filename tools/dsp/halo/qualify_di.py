"""Private, fixed-gain DI comparison. Run from the project root."""
import csv
import json
import re
import subprocess as sp
from pathlib import Path

out=Path('build-release/halo-J-di')
out.mkdir(exist_ok=True)
def run(*cmd):
    return sp.run(cmd,check=True,capture_output=True,text=True)

def meter(args):
    log=run('ffmpeg','-nostats','-hide_banner',*args,'-af',
            'astats=reset=0,loudnorm=print_format=json','-f','null','-').stderr
    report=json.loads(log[log.rfind('{'):log.rfind('}')+1])
    def stat(name):
        return float(re.findall(name+r': ([-.0-9]+)',log)[-1])
    return float(report['input_i']),float(report['input_tp']),stat('Peak level dB')-stat('RMS level dB')

source_di=Path('local-work/recordings/RigX-DI-1.wav')
if not source_di.is_file():
    source_di=Path('RigX-DI-1.wav')
if run('ffprobe','-v','error','-show_entries','stream=sample_rate,channels','-of','csv=p=0',source_di).stdout.strip()!='48000,1':
    raise ValueError('Expected 48 kHz mono')
dry=out/'input.f32'
run('ffmpeg','-y','-i',source_di,'-f','f32le',dry)
(out/'Halo.h').write_text(run('git','show','6bc3fbf:source/dsp/Halo.h').stdout)
with (out/'di.csv').open('w',newline='') as f:
    w=csv.writer(f)
    w.writerow('version voice lufs true_peak_db crest_db matched_lufs matched_peak'.split())
    for rev,inc in [('0.9.81',out),('0.9.82-J',Path('source/dsp'))]:
        exe=out/(rev+'.exe')
        sp.run(['cl.exe','/nologo','/O2','/EHsc','/std:c++20','/I'+str(inc),'tools/dsp/halo/RenderDI.cpp',
                '/Fo'+str(out/'di.obj'),'/Fe'+str(exe)],check=True)
        for voice in ('optical','bias','harmonic','vibe','vibrato','mono-safe','power'):
            channels=2 if voice in ('mono-safe','power') else 1
            raw=out/'probe.f32'
            run(exe,dry,raw,voice)
            if raw.stat().st_size!=channels*dry.stat().st_size:
                raise ValueError('Frame count')
            args=['-f','f32le','-ar','48000','-ac',str(channels),'-i',raw]
            level,peak,crest=meter(args)
            if rev=='0.9.82-J' and voice in ('vibe','vibrato'):
                print(voice,'raw true peak on supplied DI',peak,'dBTP')
            wav=out/(voice+'-'+rev+'.wav')
            run('ffmpeg','-y',*args,'-af',f'volume={-27-level}dB','-c:a','pcm_f32le',wav)
            matched,tp,_=meter(['-i',wav])
            if tp>=0 or abs(matched+27)>.2:
                raise ValueError((voice,matched,tp))
            w.writerow([rev,voice,level,peak,round(crest,3),matched,tp])
            f.flush()
