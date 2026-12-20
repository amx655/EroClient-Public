"""Offline procedural SFX. Run from repo root with numpy, scipy and ffmpeg/libopus."""
import argparse
import hashlib
from pathlib import Path
import subprocess

import numpy as np
from scipy.signal import butter, sosfilt

RATE = 48000
# The shipped executable indexes these directory names directly.
PACKS = {'Thock': 'midnight', 'Creamy': 'flow', 'Marble': 'crystal',
         'Magnetic': 'competitive', 'Sakura': 'sakura'}
EVENTS = [*range(32), *range(35, 40)]
# Housing modes: frequency, decay in ms, amplitude. Short decays avoid ringing.
MODES = {
    'Thock': [(148, 32, 1), (322, 19, .65), (570, 9, .33), (1150, 4, .12)],
    'Creamy': [(248, 24, .8), (386, 21, .6), (620, 13, .32), (930, 8, .2)],
    'Marble': [(335, 17, .7), (578, 15, .8), (978, 10, .48), (1550, 5, .22)],
    'Magnetic': [(260, 13, .56), (468, 12, .83), (816, 6, .5), (1290, 3, .18)],
    'Sakura': [(208, 28, .7), (313, 20, .68), (497, 14, .42), (780, 9, .19)],
}


def filter_at(x, hz, mode='lowpass'):
    return sosfilt(butter(3, hz, mode, fs=RATE, output='sos'), x)


def synth(pack, event, variant):
    rng = np.random.default_rng(9701 + list(PACKS).index(pack)*500 + event*7 + variant)
    t = np.arange(RATE * 3 // 4) / RATE
    x = np.zeros_like(t)
    tuning = rng.uniform(.96, 1.04)
    timing = rng.uniform(.93, 1.07)
    # A contact, travel and release share a housing, but excite different modes.
    def tap(ms, pitch=1, gain=1, decay=1):
        u = np.maximum(0, t-ms*.001*timing)
        attack = .0024 if pack == 'Creamy' else .00085
        body = np.zeros_like(t)
        for hz, length, amp in MODES[pack]:
            w = 2*np.pi*hz*pitch*tuning*rng.uniform(.985, 1.015)
            body += amp*rng.uniform(.84, 1.16)*np.sin(w*u)*np.exp(-1000*u/(length*decay))
        if pack == 'Thock':
            body += .6*np.sin(2*np.pi*(98*pitch*u+.44*(1-np.exp(-85*u))))*np.exp(-34*u/decay)
        elif pack == 'Creamy':
            body = np.tanh(1.6*body) + .24*filter_at(rng.normal(size=t.size), 710)*np.exp(-42*u)
        elif pack == 'Marble':
            body += .27*np.interp(u-.008, t, body, left=0)*np.exp(-42*u)
        elif pack == 'Magnetic':
            body += .65*np.sin(2*np.pi*(945*u+.8*(1-np.exp(-450*u))))*np.exp(-290*u)
        else:
            body += .28*np.sin(2*np.pi*392*pitch*u)*np.exp(-40*u)*np.sin(94*u)
        x[:] += gain*body*(1-np.exp(-u/attack))

    def air(ms, length, low, high, level, rise=.08):
        u = np.clip((t-ms*.001*timing)/(.001*length), 0, 1)
        noise = filter_at(rng.normal(size=t.size), [low, high], 'bandpass')
        env = np.minimum(1, u/rise)**1.5 * (1-u)**2
        x[:] += level*noise*env / (noise.std()*(1-rise)**2)

    def glide(ms, length, start, end, gain):
        u = np.clip((t-ms*.001*timing)/(.001*length), 0, 1)
        phase = 2*np.pi*tuning*.001*length*(start*u+(end-start)*u*u/2)
        x[:] += gain*np.sin(phase)*np.sin(np.pi*u)**1.4

    if event == 0:  # dry compressed pop, then a light switch return
        air(0, 44, 390, 2950, .85, .035)
        tap(1, 1.18, .83, .46)
        tap(38, 1.48, .18, .32)
    elif event == 1:
        for k in (0, 9, 21, 64):
            air(k, 84, 160, 2150, .58)
            tap(k, .82, .66, .76)
    elif event == 2:
        tap(0, .86)
        glide(3, 112, 220, 84, .92)
        air(12, 131, 110, 690, .32, .3)
        tap(94, 1.12, .34)
    elif event in (3, 5):  # hammer swing / ninja slash
        air(0, 127, 180, 1060, .36, .31)
        if event == 3:
            tap(4, .63, 1.15, 1.28)
            glide(0, 85, 148, 72, .83)
        else:
            air(47, 132, 860, 2890, .57, .24)
            tap(83, 1.48, .72)
    elif event in (4, 6, 7, 13, 16):
        # impact, explosion, blade, landing and collapse
        pitch, tail, mass = {4:(.68, 1.42, 1.15), 6:(.58, 1.7, 1.4),
                             7:(1.3, .61, .37), 13:(.78, .57, .44), 16:(.92, 1.1, .9)}[event]
        tap(0, pitch, 1, tail)
        glide(0, 92*tail, 154, 69, mass)
        air(0, 46*tail, 180, 1280, .31)
        if event == 6:
            air(4, 370, 68, 1040, .92)
            for ms in (48, 103, 162):
                tap(ms, .65, .32)
        elif event == 16:
            for k in range(3):
                tap(51+62*k, .96-.19*k, .83-.15*k)
            air(47, 211, 180, 750, .3)
        elif event == 7:
            tap(23, .91, .65)
            air(17, 69, 810, 2600, .43)
        elif event == 13:
            air(14, 92, 96, 461, .38)
    elif event in (8, 9):
        tap(0, 1.24, .74, .68)
        if event == 8:
            glide(0, 119, 712, 180, .58)
            air(1, 127, 620, 2060, .13)
        else:
            glide(0, 56, 287, 592, .51)
            tap(42, 1.59, .4, .54)
    elif event in (11, 12, 19):  # voiced source through moving vowel formants
        from scipy.signal import iirpeak, lfilter
        duration = {11:.134, 12:.274, 19:.442}[event]*timing
        u = np.clip(t/duration, 0, 1)
        contour = {11:[325, 381, 238, 195, 175], 12:[273, 354, 286, 192, 155],
                   19:[256, 446, 318, 389, 204]}[event]
        f0 = np.interp(u, [0, .14, .46, .68, 1], contour)*tuning*(1+.027*np.sin(2*np.pi*8*t))
        phase = 2*np.pi*np.cumsum(f0)/RATE
        source = sum(np.sin(n*phase)/n**.81 for n in range(1, 15))
        source += .037*rng.normal(size=t.size)
        def vowel(modes):
            return sum(lfilter(*iirpeak(hz, q, fs=RATE), source)*weight for hz,q,weight in modes)
        ah = vowel([(890, 3, 1), (1340, 5, .91), (2390, 6, .38)])
        oo = vowel([(430, 3, 1), (910, 4, .65), (1850, 5, .19)])
        opening = np.interp(u, [0, .12, .43, .64, 1], [.08, 1, .85, .37, .03])
        if event == 19:
            opening += .51*np.exp(-((u-.74)/.11)**2)
        env = np.minimum(1, u*16)*(1-u)**.63
        if event == 19:
            env *= 1-.79*np.exp(-((u-.5)/.075)**2)
        x += env*(opening*ah + (1-opening)*oo + .11*source)
        tap(0, 1, .1, .53)
    elif event in (14, 15):
        tap(0, .9, .42, .55)
        air(0, 149, 320, 1340, .39, .22)
        air(27, 118, 1040, 2540, .17, .48)
        if event == 14:
            air(79, 164, 710, 2110, .37, .25)
            glide(75, 98, 266, 439, .26)
    elif event == 18:
        for k in range(5):
            air(18*k, 52, 480, 1790, .42-k*.05)
        tap(0, 1.12, .21, .4)
    elif event in (10, 20, 21, 22, 23, 30, 31):
        # Distinct stop positions and rebounds of a switch / latch.
        hits = {10:[(0,1,.74),(59,1.21,1)], 20:[(0,1.2,.6),(19,1,.8),(36,.84,.52)],
                21:[(0,1.38,.76),(12,.9,1),(49,1.25,.21)], 22:[(0,1.07,.69),(24,.65,1)],
                23:[(0,1.55,1),(33,1.43,.46),(55,1.26,.18)],
                30:[(0,.93,1),(73,.96,.85)], 31:[(0,1.69,1),(6,1.04,.36)]}
        for ms, pitch, level in hits[event]:
            tap(ms, pitch, level, .68 if event != 22 else .94)
            air(ms, 14, 730, 2740, .18*level)
        if event in (10, 20, 23):
            air(4, 68, 600, 1720, .21)
    else:  # pickups and flags: rhythmic stepped key patterns
        pattern = {17:[0,4,7,12], 24:[0,7], 25:[4,0,4], 26:[-5,0], 27:[0,0,7],
                   28:[7,12,7], 29:[-5,4,7], 35:[4,0,-5], 36:[-5,0,4], 37:[0,5,9],
                   38:[9,5,0], 39:[0,4,7,7,12]}[event]
        spacing = {17:53,24:64,25:47,26:84,27:38,28:63,29:72,35:92,36:88,37:59,38:59,39:91}[event]
        for k, note in enumerate(pattern):
            r = 2**(note/12)
            tap(spacing*k, .82*r, .74, .81)
            glide(spacing*k, 79, 261*r, 256*r, .32)
    cutoff = {'Thock':2350, 'Creamy':1950, 'Marble':3330, 'Magnetic':3190, 'Sakura':2670}[pack]
    x = filter_at(filter_at(x, 55, 'highpass'), cutoff)
    last = np.flatnonzero(abs(x) > max(abs(x))*.004)[-1]
    x = x[:last+960]
    x[:72] *= np.sin(np.linspace(0, np.pi/2, 72))**2
    x[-960:] *= np.cos(np.linspace(0, np.pi/2, 960))**2
    weighted = filter_at(x, 120, 'highpass')
    x *= min(.52/max(abs(x)), .071/np.sqrt(np.mean(weighted**2)))
    return x.astype('<f4')


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--check', action='store_true')
    check = parser.parse_args().check
    seen = set()
    for p, name in PACKS.items():
        root = Path('data/audio/studio') / name
        root.mkdir(parents=True, exist_ok=True)
        levels = []
        for e in EVENTS:
            for v in range(3):
                file = root / f'{e}_{v}.opus'
                x = synth(p, e, v)
                if not check:
                    subprocess.run(['ffmpeg','-v','error','-threads','1','-y','-f','f32le','-ar','48000','-ac','1',
                                    '-i','-','-c:a','libopus','-b:a','80k','-fflags','+bitexact',
                                    '-flags:a','+bitexact',str(file)],input=x.tobytes(),check=True)
                data = file.read_bytes()
                assert data[:4] == b'OggS' and data[28:38] == b'OpusHead\x01\x01' and len(data) < 65536
                digest = hashlib.sha256(data).digest()
                assert digest not in seen
                seen.add(digest)
                pcm = subprocess.check_output(['ffmpeg','-v','error','-threads','1','-xerror','-i',str(file),'-f','f32le','-'])
                y = np.frombuffer(pcm, '<f4')
                rms = 10*np.log10(np.mean(y*y))
                assert len(x) == len(y) <= RATE and max(abs(y)) < .96 and -38 < rms < -14, (file,rms)
                assert abs(y[0]) < .04 and abs(y[-1]) < .04, file
                levels.append((len(y)/48, max(abs(y)), rms))
        print(p, len(levels), np.min(levels,axis=0), np.max(levels,axis=0), flush=True)


if __name__ == '__main__':
    main()
