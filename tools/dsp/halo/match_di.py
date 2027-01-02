"""Local RigX mono DI checks. Run from the RenderDI.ps1 output folder."""
import array
import json
import math
import subprocess
import statistics
import sys


def ff(name, *options):
    return subprocess.run(["ffmpeg","-hide_banner","-nostats","-f","f32le","-ar","48000",
                           "-ac","1","-i",name+".f32",*options],check=True,capture_output=True)


def loudness(name):
    log=ff(name,"-af","loudnorm=print_format=json","-f","null","-").stderr.decode()
    report=json.loads(log[log.rfind("{"):log.rfind("}")+1])
    return float(report["input_i"]),float(report["input_tp"])


def read(name):
    data=array.array("f")
    with open(name+".f32","rb") as stream:
        data.frombytes(stream.read())
    return data


if __name__=="__main__":
    metrics={key:loudness(key) for key in ("old","new")}
    print("Mono integrated LUFS / dBTP",metrics)
    target=math.floor(min(i-peak-2 for i,peak in metrics.values()))
    if not math.isfinite(target):
        raise ValueError("No measurable audio")
    for name,version in (("old","0.9.81"),("new","current")):
        gain=target-metrics[name][0]
        path="HALO-"+version+"-matched.wav"
        ff(name,"-af",f"volume={gain}dB","-c:a","pcm_f32le","-y",path)
        print(path, "gain",round(gain,2),"dB, target",target,"LUFS")
    if len(sys.argv)>1:
        subprocess.run(["ffmpeg","-v","error","-y","-i",sys.argv[1],"-af",
                        "pan=mono|c0=c0","-ar","48000","-f","f32le","session.f32"],check=True)
        a,b=read("new"),read("session")
        if not a or len(a)!=len(b):
            raise ValueError("Session length mismatch")
        residual=sum((y-max(-1,min(1-2**-23,x)))**2 for x,y in zip(a,b))
        print("Samples above full scale",sum(abs(x)>=1 for x in a))
        print("RMS residual after 24-bit ceiling, dBFS",10*math.log10(max(1e-30,residual/len(a))))


    print("Center Hz, energy delta dB, 10-90 percentile gain span dB (old, new)")
    for hz in (110,220,440,880,1760,3520):
        def energy(name):
            filters = [f"bandpass=f={hz}:width_type=o:width=1"]*2+["aresample=12000"]
            audio=array.array("f")
            audio.frombytes(ff(name,"-af",",".join(filters),"-f","f32le","-").stdout)
            return [sum(x*x for x in audio[i:i+600]) for i in range(0,len(audio)-600,600)]
        dry,old,new=map(energy,("input","old","new"))
        def span(signal):
            gains=[10*math.log10(max(1e-15,y/x)) for x,y in zip(dry,signal) if x>.0006]
            deciles=statistics.quantiles(gains,n=10)
            return round(deciles[-1]-deciles[0],2)
        print(hz,round(10*math.log10(sum(new)/sum(old)),2),span(old),span(new))
