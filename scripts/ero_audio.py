"""Build the four approved banks offline, preserving Competitive byte for byte."""
import argparse
import hashlib
import subprocess
from pathlib import Path
import numpy as np
import scipy.signal as ss

R=48000
t=np.arange(14400)/R
def band(x,a,b):return ss.sosfilt(ss.butter(3,[a,b],fs=R,btype='band',output='sos'),x)
def ceramic_magnetic(k,e,v):
 rng=np.random.default_rng(3127+k*560+e*32+v);u=rng.uniform
 pitch=[1,.91,.8,.63,1.05][e]*u(.91,1.09)
 def E(at,attack,tail):
  x=np.maximum(0,t-at);return -np.expm1(-x/attack)*np.exp(-x/tail)
 def N(a,b):
  x=band(rng.standard_normal(len(t)),a,b);return x/x.std()
 def press(dt,p):
  f=[142,329,610,775,917,1056,1434,1730,2580] if not k else [320,790,1127,1266,1452,1691,2063,2180,2430,2718,3530]
  amp=[.21,.37,.36,.67,.54,.64,.44,.35,.3] if not k else [.18,.32,.55,.77,.49,.58,.39,.52,.37,.36,.21]
  y=0
  for h,g in zip(f,amp):
   phase=2*np.pi*h*p*u(.966,1.035)*(t-dt)+u(-2,2)
   y+=np.sin(phase)*g*u(.7,1.3)*E(dt,.00016,u(.0019,.0037)*(1.44 if k else 1)*min(1.6,1.1/p))
  y+=.73*N(910,3950 if k else 2900)*E(dt,.00008,.0013)
  y+=.28*N(210,970 if not k else 1630)*E(dt,.0006,.011)
  return y
 def puff(a,b,at,dec,vol):
  x=np.maximum(t-at,0)
  return vol*np.sin(2*np.pi*(b*x-(a-b)*.012*np.expm1(-x/.012)))*E(at,.0009,dec)
 y=press(0,pitch)
 if e==0:y+=press(u(.026,.052),pitch*1.15)*.39
 if e==1:
  y+=.47*press(.008,pitch*.67)+.19*press(u(.032,.045),pitch*1.28)
  y+=puff(362,125,0,.016,.96)+puff(210,510,.013,.012,.54)+N(220,860)*E(.002,.003,.023)*.35
 if e==2:
  y*=.68
  y+=.64*N(130,415)*E(0,.004,.027)+.55*N(382,834)*E(.007,.021,.046)+.29*N(870,1700)*E(.025,.026,.044)
  y+=puff(122,271,.002,.021,.41)
 if e==3:
  y+=.62*press(.0031,pitch*.88)+puff(216,106,0,.02,1.31)+.71*N(140,720)*E(0,.00065,.014)+.2*N(415,1430)*E(.004,.002,.017)
 if e==4:
  y*=.77
  y+=puff(209,521,0,.008,.69)+puff(425,118,.006,.019,1.22)+N(580,1320)*E(.004,.001,.014)*.33+N(208,540)*E(.009,.006,.018)*.28
 y=band(y,80,3900 if k else 3360)
 y=np.tanh(y*.77)*np.clip((.28-t)/.08,0,1)
 y*=min(.76/max(abs(y)),[4.1,6.3,5.9,6.7,5.65][e]/np.linalg.norm(band(y,230,5000)))*u(.94,1.03)
 return y
def soft_body_tap(k,e,v):
 rng=np.random.default_rng(873+k*610+e*53+v);u=rng.uniform
 pitch=[1,.89,1.04,.69,1.02][e]*u(.93,1.07)
 def E(at,attack,tail):
  x=np.maximum(t-at,0)
  return -np.expm1(-x/attack)*np.exp(-x/tail)
 def N(a,b):
  x=band(rng.standard_normal(len(t)),a,b);return x/x.std()
 def swell(a,b,at,dec):
  x=np.maximum(0,t-at)
  return np.sin(2*np.pi*(b*x+(a-b)*.009*(-np.expm1(-x/.009))))*E(at,.0014,dec)
 def key(dt,p):
  if k:
   # tightly damped downstroke with a short, hollow return
   y=N(1190*p,2900*p)*E(dt,.00012,.00162)
   for f in [1265,1523,1640,1898,2085,2507]:
    y+=u(.25,.55)*np.sin(t*6.283185*f*p*u(.97,1.03))*E(dt,.00009,u(.0016,.0027))
   y+=.19*N(825*p,1480*p)*E(dt,.00032,.004)
   y+=.12*N(1400,2350)*E(dt+u(.008,.014),.00026,.003)
  else:
   y=.9*N(1040*p,3200*p)*E(dt,.00023,.0035)
   for f in (1054,1218,1312,1898,2109,2601):
    y+=u(.19,.39)*np.sin(t*6.283185*f*p*u(.95,1.05))*E(dt,.0002,u(.003,.006))
   y+=.25*N(1000*p,2500*p)*E(dt+.003,.0008,.013)
   y+=.47*swell(173*p,110*p,dt,.021)+.24*N(95,265)*E(dt,.002,.022)
   for off in [.004,.009,.016,.022]:
    y+=u(.06,.14)*N(790,2420)*E(dt+off,.0004,.006)
  return y
 y=key(0,pitch)
 if e==0:
  y+=u(.27,.53)*key(u(.034,.065),pitch*1.12)
 if e==1:
  y+=.58*key(.006,pitch*.83)+.24*key(.031,pitch*1.04)
  y+=.48*swell(350,125,0,.017)+.39*swell(200,540,.016,.012)+.21*N(250,900)*E(.002,.003,.021)
  for a in [.012,.021,.024,.041]:y+=.16*swell(u(275,410),u(490,780),a,.0045)
 if e==2:
  y*=.22
  y+=.41*N(130,430)*E(0,.003,.022)+.38*N(360,825)*E(.004,.019,.056)+.23*N(880,1750)*E(.018,.023,.06)
  y+=.18*swell(156,295,.002,.016)
 if e==3:
  y+=.57*key(.0026,pitch*.87)+1.01*swell(212,101,0,.018)+.62*N(140,730)*E(0,.0008,.012)+.23*N(490,1480)*E(.003,.002,.011)
 if e==4:
  y*=.66
  y+=.4*swell(211,463,0,.006)+.84*swell(422,130,.004,.014)+.37*N(623,1560)*E(.002,.001,.012)+.22*N(201,552)*E(.007,.004,.014)
 if k and e:y*=np.exp(-t/(.24 if e==2 else .064))
 y=band(y,78,3750 if k else 4000)
 y=np.tanh(y*.94)*np.clip((.28-t)/.08,0,1)
 y*=min(.78/max(abs(y)),[3.05,5.6,5.0,6.1,5.1][e]/np.linalg.norm(band(y,210,5400)))*u(.93,1)
 return y*(1.08 if k else 1)

PACKS = ('ceramic', 'magnetic', 'softbody', 'softtap')
EVENTS = [*range(32), *range(35, 41)]
# Key, grip, lift, palm and soft projectile. Entries match the DDNet sound IDs.
KINDS = [4,4,4,3,3,2,3,3,4,1,0,3,3,3,2,2,3,2,0,1,2,1,1,0,0,0,4,4,2,0,0,3,None,None,None,3,1,0,0,2,0]
BASE = {0,4,15,21,40}
RATIOS = [1,.83,.7,1.23,1,1.31,.58,.78,1.36,1.43,1.14,1.16,.87,.89,1.24,1,.65,.82,.84,.71,1.46,1,.91,1.23,1.26,.97,1.13,1.27,1.4,.81,.77,1.32,1,1,1,.81,1.14,1.16,1.31,1.16,1]

def sample(pack, event, v):
    synth = ceramic_magnetic if pack < 2 else soft_body_tap
    kind = KINDS[event]
    def voice(index):
        return synth(pack % 2, index, v if event in BASE else 10 + event * 4 + v)
    x = voice(kind)[:int(R * [.096,.165,.27,.15,.14][kind])]
    if event not in BASE:
        x = ss.resample_poly(x, 100, round(100 * RATIOS[event]))
        if event in (1, 2, 6, 12, 16, 24, 25, 26, 27, 28, 36, 39):
            delay = int(R * (.022 if event < 3 else .052))
            layer = voice(0 if event >= 24 else 3)[:int(.14 * R)]
            size = max(len(x), delay + len(layer))
            x = np.pad(x, (0, size-len(x))) + np.pad(layer, (delay, size-delay-len(layer))) * .53
        if event in (3, 18, 20):
            x = .37 * band(x, 100, 1150)
        x[-240:] *= np.linspace(1, 0, 240)
        x *= min(1, .78 / max(abs(x)))
    return np.rint(x*32767).astype('<i2')

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--check',action='store_true')
    check = parser.parse_args().check
    seen = set()
    for i,pack in enumerate((*PACKS,'competitive')):
        root = Path('data/audio/studio') / pack
        if not check and i < 4:
            root.mkdir(parents=True,exist_ok=True)
            for event in EVENTS:
                for v in range(4):
                    subprocess.run(['ffmpeg','-v','error','-y','-f','s16le','-ar','48000','-ac','1','-i','-','-c:a','libopus','-b:a','96k','-fflags','+bitexact','-flags:a','+bitexact',str(root/f'{event}_{v}.opus')], input=sample(i,event,v).tobytes(),check=True)
        expected = {f'{e}_{v}.opus' for e in EVENTS if i < 4 or e < 40 for v in range(4 if i < 4 else 3)}
        assert {f.name for f in root.glob('*.opus')} == expected
        for f in sorted(root.glob('*.opus')):
            data = f.read_bytes()
            assert data[28:38] == b'OpusHead\x01\x01' and len(data) < 65536
            digest = hashlib.sha256(data).digest()
            assert digest not in seen
            seen.add(digest)
            pcm = subprocess.check_output(['ffmpeg','-v','error','-xerror','-i',str(f),'-f','f32le','-'])
            y = np.frombuffer(pcm,'<f4')
            assert 480 <= len(y) <= R and .005 < np.max(abs(y)) < .99, f
        print(pack,len(expected),flush=True)

if __name__ == '__main__':
    main()
