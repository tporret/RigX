"""Build the offline Phase I report from the checked-in baseline and local results."""
from pathlib import Path
import csv
import math
from html import escape

base=Path(__file__).resolve().parents[3]/'docs/dsp/halo'
root=base/'qualification'
def rows(name):
    with (root/(name+'.csv')).open() as f:
        return [{k:(v if k in ('voice','version','section','node') else float(v))
                 for k,v in r.items()} for r in csv.DictReader(f)]
def table(labels,data):
    return '<div class="scroll"><table><tr>'+''.join('<th>'+x+'</th>' for x in labels.split('|'))+'</tr>'+''.join(
        '<tr>'+''.join('<td>'+escape(str(x))+'</td>' for x in row)+'</tr>' for row in data)+'</table></div>'

palette=['#007b77','#ce5124','#5156ab','#a27905','#a12973']
def plot(title,series,xt,yt,log=False):
    def x(v):
        f=math.log if log else float
        return 62+674*(f(v)-f(xt[0]))/(f(xt[-1])-f(xt[0]))
    def y(v):
        return 215-192*(v-yt[0])/(yt[-1]-yt[0])
    result=f'<figure><h3>{title}</h3><svg viewBox="0 0 790 253" role="img" aria-label="{title}">'
    for u in xt:
        result+=f'<path d="M{x(u)} 23v192"/><text x="{x(u)}" y="239">{u:g}</text>'
    for v in yt:
        result+=f'<path d="M62 {y(v)}h674"/><text x="32" y="{y(v)+5}">{v:g}</text>'
    legend=''
    for color,(label,pts) in zip(palette,series):
        points=' '.join(f'{x(u):.2f},{y(max(yt[0],min(v,yt[-1]))):.2f}' for u,v in pts)
        result+=f'<polyline points="{points}" stroke="{color}" />'
        legend+=f'<b style="color:{color}">{label}</b> '
    return result+'</svg><figcaption>'+legend+'</figcaption></figure>'

response=rows('response')
voices=list(dict.fromkeys(r['voice'] for r in response))
timing=rows('timing')
di=rows('di')
windows=rows('windows')
spec=rows('spectrum')
stats=rows('repeat')
assert len(response)==6720 and len(di)==14 and len(spec)==21
assert len(stats)==10 and sum(r['max_us']>1e6*32/192000 for r in stats)==6
freq=[20,50,100,200,500,1000,2000,5000,10000,20000]
out=['''<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width">
<title>RigX · HALO qualification · 0.9.82-I</title>
<style>
*{box-sizing:border-box}body{font:16px/1.55 system-ui;margin:auto;max-width:1030px;padding:4%;background:#f4f6f6;color:#15323b}
header{background:#113341;color:white;padding:32px;border-radius:16px}h1{font-size:clamp(30px,5vw,54px);margin:.2em 0;line-height:1.1}
h2{margin-top:2em;border-top:2px solid #a6bebf;padding-top:.7em}h3{margin:0;font-size:17px}
strong,summary{color:#006963}summary{cursor:pointer;font-weight:650;padding:12px}
figure,details,.scroll{background:white;margin:14px 0;border-radius:10px;padding:14px}figure{break-inside:avoid}
svg{width:100%;fill:none}path{stroke:#dbe2e5}polyline{stroke-width:2.3}text{font:14px system-ui;fill:#425b61;text-anchor:middle}
b{margin-right:14px}table{border-collapse:collapse;width:100%;font-size:14px;font-variant-numeric:tabular-nums}
td,th{padding:7px;text-align:right;border-bottom:1px solid #dfe9ea;white-space:nowrap}td:first-child,th:first-child{text-align:left}
.scroll{overflow:auto}aside{background:#fff0d9;padding:18px;border-radius:8px;margin:20px 0}
</style><header>RIGX &nbsp; / &nbsp; DSP ENGINEERING &nbsp; / &nbsp; 0.9.82-I
<h1>HALO qualification</h1>31 December 2026 &nbsp; · &nbsp; Windows Release &nbsp; · &nbsp; Five modes, seven voice settings</header>
<aside><strong>Review before release</strong> &nbsp; Vibrato reached +6.68 dBTP on the raw DI. A hot 9,001 Hz tone produced a −37.9 dBc folded component. Uni-Vibe missed the 192 kHz / 32-frame deadline in six of ten repeat runs. These observations remain open even when regression tests pass.</aside>
<h2>01 &nbsp; Signal integrity</h2>
<p><strong>105 of 105 Release tests passed.</strong> The regression gate compares 355 audio measurements, 6,720 frozen responses, 21 spectral summaries, 189 harmonics, 441 sideband bins and 257 waveform samples. Timing and private DI results are reviewed separately.</p>
<p>All 200 combinations produced sample-identical stereo output against the single-buffer reference. Tested 44.1, 48, 88.2, 96 and 192 kHz at powers of two from 16 through 2,048 frames. Each mode received half a second of unequal stereo with hot impulses. Latency reported by HALO was zero. Filter group delay is measured separately below.</p>''']
out.append(table('Measurement|Observed|Target|Result',[
('Free-rate error','2.21 × 10⁻⁹ %','< 0.01%','Pass'),
('Host accumulator drift','9.47 × 10⁻¹⁰ samples','< 1 sample','Pass'),
('Tap error at 120 BPM','5.29 × 10⁻¹⁰ ms','< 1 ms','Pass'),
('Mono sum error','5.97 × 10⁻⁸','< 10⁻⁶','Pass'),
('Power error','7.16 × 10⁻⁷','< 2 × 10⁻⁶','Pass'),
('C++ new calls in checked processing','0','0','Pass'),
('Last second of 10 s tail','0 peak','< 10⁻⁷','Pass')]))
out.append('''<p>Upper bounds are rounded outward. The clock check measures the accumulator before waveform smoothing. Eight chained instances were stressed with rate jumps, switching and expression changes. The allocation probe intercepts C++ new, including aligned and array forms. It does not intercept arbitrary C malloc calls. No subnormal or nonfinite output was detected in these buffers.</p>
<h2>02 &nbsp; Frozen response and modulation</h2>
<p>Expand each voice to inspect four stationary LFO phases at 85% depth, full mix and 48 kHz. After 65,536 settling samples, a 0.001 impulse drives a 65,536-point FFT. Traces cover the nearest bins to 20 Hz–20 kHz. Phase wraps at ±180°. Delay uses the local phase difference across two adjacent bins and is sensitive near nulls. Plot limits clip extreme values. CSVs retain the full data.</p>
<p>In Chorus the upper notch shifts from about 1.34 kHz at phase zero to 7.74 kHz at quarter cycle. Harmonic uses the 650 Hz default crossover. These snapshots exclude the optical memory of a moving sweep.</p>''')
for voice in ['chorus','vibrato','harmonic','bias','optical','mono_safe','power']:
    out.append('<details'+(' open' if voice=='chorus' else '')+'><summary>'+voice.replace('_',' ').title()+'</summary>')
    for field,label,yt in [('gain_db','Gain · dB vs Hz',[-40,-30,-20,-10,0,10]),('phase_deg','Phase · degrees vs Hz',[-180,-90,0,90,180]),('group_samples','Group delay · samples vs Hz',[-100,-50,0,50,100])]:
        out.append(plot(label,[(str(int(ph*360))+'°',[(r['hz'],r[field]) for r in response if r['voice']==voice and r['phase']==ph]) for ph in (0,.25,.5,.75)],freq,yt,True))
    for name,axis,label,xt in [('partials','harmonic','Harmonics · dBc vs order',list(range(2,11))),('sidebands','offset_hz','Sidebands · dBc vs Hz from carrier',list(range(-40,41,10)))]:
        data=rows(name)
        out.append(plot(label,[(str(level)+' peak',[(r[axis],r['dbc']) for r in data if r['voice']==voice and r['peak']==level]) for level in (.03,.25,.9)],xt,[-120,-90,-60,-30,0,10]))
    out.append('</details>')
out.append('''<h2>03 &nbsp; Distortion and alias screening</h2>
<p>4 Hz sine modulation at 85% depth, left channel, 48 kHz. Analyze the final second after two seconds of settling. THD sums orders 2–10 of 997 Hz in quadrature. IMD3 compares 770 and 1,451 Hz to equal 997 and 1,224 Hz tones. Discrete bins exclude nearby modulation sidebands but cannot separate coincident products. The 9,001 Hz third harmonic folds to 20,997 Hz at 48 kHz. The control repeats that bin at 96 kHz. This is a narrow alias probe, not broadband alias energy. Values below −110 dBc are treated as a floor for comparisons.</p>''')
out.append(table('Voice|Peak|THD dBc|IMD3 dBc|Fold dBc|96k control dBc|DC dBFS',[[r['voice'],r['peak']]+[round(r[k],1) for k in ('thd_dbc','imd3_dbc','fold3_dbc','control96_dbc','dc_dbfs')] for r in spec]))
out.append('<h2>04 &nbsp; Control and circuit references</h2>')
out.append(plot('LFO before slew · amplitude vs cycles',[(k,[(r['phase'],r[k]) for r in rows('waves')]) for k in ('sine','triangle','up','down','square')],[0,.25,.5,.75,1],[-1,-.5,0,.5,1]))
optics=rows('../OPTICS_TRANSIENT')[::4]
out.append(plot('Lamp and recovery · normalized state vs ms',[(k,[(r['ms'],r[k]) for r in optics]) for k in ('lamp','memory')],[0,250,500,750,1000],[0,.25,.5,.75,1]))
out.append(plot('CdS cells · MΩ vs ms',[(k,[(r['ms'],r[k]/1e6) for r in optics]) for k in ('ohm1','ohm2','ohm3','ohm4')],[0,250,500,750,1000],[0,1,2,3,4]))
out.append('''<p>Existing behavioral LTspice fixtures validate reduced circuits. Optical gain error was below 0.000155, Bias below 0.000195 and Harmonic complex error below 0.000001. Uni-Vibe uses a frozen bridge comparison and a separate optical trajectory check. Maximum relative resistance error in the optical trajectory was 0.037034%. No physical vintage amplifier or pedal was measured.</p>
<h2>05 &nbsp; Guitar DI</h2><p>122.905 s of 48 kHz mono guitar without amp or cabinet. Sine at 4 Hz / 65% for tremolos, 1.4 Hz / 85% for Vibe, 0.65 Hz / 85% for pan. Full mix except 70% for stereo pan. Fixed gains target −27 LUFS on listening files only. Raw peaks above zero need headroom before conversion to a fixed-point output.</p>''')
out.append(table('Version|Voice|LUFS|dBTP|Crest dB|Matched LUFS|Matched dBTP',[list(r.values()) for r in di]))
out.append('<p>Median 0.9.82 minus 0.9.81 changes in matched 50 ms windows. Quiet and loud use the outer RMS quartiles of active input. Attacks rise over 8 dB in one window. Decays fall over 6 dB in 200 ms and are still falling. These are level proxies, not manually identified picking techniques.</p>')
out.append(table('Voice|Quiet RMS Δ|Loud RMS Δ|Attack peak Δ|Decay RMS Δ',[[v]+[next(r[k] for r in windows if r['voice']==v and r['section']==s) for s,k in [('quiet','median_rms_delta_db'),('loud','median_rms_delta_db'),('attack','median_peak_delta_db'),('decay','median_rms_delta_db')]] for v in sorted({r['voice'] for r in windows})]))
out.append('<h2>06 &nbsp; Callback timing</h2><p>2,000 timed calls per row after 200 warmups. Microseconds of wall time include Windows scheduling. At 192 kHz and 32 frames the budget is 166.67 µs. The isolated repeat peaked at 419.9 µs. Every repeat had a p99 under budget. Timing is diagnostic and machine-specific.</p>')
out.append(table('Mode|Hz|Frames|Median µs|p95|p99|Max|Budget µs',[[['Optical','Bias','Harmonic','Chorus','Pan'][int(r['mode'])],int(r['sample_rate']),int(r['block']),r['median_us'],r['p95_us'],r['p99_us'],r['max_us'],round(1e6*r['block']/r['sample_rate'],2)] for r in timing]))
out.append('<details><summary>Isolated 192 kHz / 32-frame repeat runs</summary>'+table('Run|Median µs|p95|p99|Max µs|Above budget',[[i,r['median_us'],r['p95_us'],r['p99_us'],r['max_us'],'Yes' if r['max_us']>1e6/6000 else 'No'] for i,r in enumerate(stats,1)])+'</details>')
out.append('<p>See QUALIFICATION.md for reproduction steps and the regression policy. Measurements are local to this build.</p></html>')
(root/'HALO-0.9.82-I.html').write_text('\n'.join(out),encoding='utf-8')
