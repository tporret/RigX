"""Run in build-release/halo-di-pan after RenderDI.ps1 -Pan. Fixed gain only."""
from array import array
import json
from pathlib import Path
import subprocess


def meter(*args):
    log = subprocess.run(['ffmpeg','-nostats','-hide_banner',*args,'-af',
                          'loudnorm=print_format=json','-f','null','-'],
                         check=True,capture_output=True,text=True).stderr
    report = json.loads(log[log.rfind('{'):log.rfind('}')+1])
    return float(report['input_i']),float(report['input_tp'])


if __name__ == '__main__':
    dry = array('f',Path('input.f32').read_bytes())
    for law in ('mono-safe','power'):
        audio = array('f',Path(law+'.f32').read_bytes())
        if len(audio)!=2*len(dry):
            raise ValueError('stereo frame count')
        if law=='mono-safe':
            error=max(abs(.5*(l+r)-x) for l,r,x in zip(audio[::2],audio[1::2],dry))
        else:
            radius=.3*2**.5+.7
            error=max(abs(l*l+r*r-(radius*x)**2) for l,r,x in zip(audio[::2],audio[1::2],dry))
        if not error<2e-6:
            raise ValueError((law,error))
        args=['-f','f32le','-ar','48000','-ac','2','-i',law+'.f32']
        level,peak=meter(*args)
        gain=min(-24-level,-2-peak)
        path='HALO-'+law+'.wav'
        subprocess.run(['ffmpeg','-v','error','-y',*args,'-af',f'volume={gain}dB',
                        '-c:a','pcm_f32le',path],check=True)
        print(law,'error',error,'raw',level,peak,'matched',meter('-i',path))
