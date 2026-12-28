"""The instruments of the valley. Name: files, how they are drawn out and how loud they stand beside each other."""
from orkestra import Instrument, V, W

A, C, I, M = f"{V}/Aerophones/Edge-blown Aerophones", f"{V}/Chordophones", f"{V}/Idiophones/Struck Idiophones", f"{V}/Membranophones/Struck Membranophones"
P = f"{V}/Idiophones/Plucked Idiophones"
RACK = {
    # strings that are plucked
    "tel": lambda n: Instrument(n, f"{C}/Zithers/Dan Tranh/Normal/*.wav", fall=.8, high=9000, layers=(1, 2, 3)),              # Kor
    "titrek": lambda n: Instrument(n, f"{C}/Zithers/Dan Tranh/Vibrato/*.wav", fall=.9, high=8000, layers=(1, 2)),
    "ince": lambda n: Instrument(n, f"{C}/Composite Chordophones/Strumstick/Finger/*.wav", fall=.6, high=7000, layers=(0, 1)),
    "arp": lambda n: Instrument(n, f"{C}/Composite Chordophones/Folk Harp/*.wav", fall=1.2, high=10000),
    "buyukarp": lambda n: Instrument(n, f"{C}/Composite Chordophones/Concert Harp/*.wav", fall=1.4, high=9000),
    "cimbiz": lambda n: Instrument(n, f"{C}/Zithers/Psaltery*/Pluck/*.wav", fall=.8, high=9000),
    "kontra": lambda n: Instrument(n, f"{W}/Strings/Solo Contrabass/Pizz/*.wav", fall=.4, high=3500),
    "cellopiz": lambda n: Instrument(n, f"{W}/Strings/Cello Section/pizzT/*.wav", fall=.4, high=5000),
    "kemanpiz": lambda n: Instrument(n, f"{W}/Strings/Viola Section/pizz/*.wav", fall=.4, high=6000),
    "piyano": lambda n: Instrument(n, f"{C}/Zithers/Grand Piano, Kawai/Sustains/*.wav", fall=.7, high=3200, layers=(0, 1)),   # felt between hammer and string
    # strings that are bowed
    "cello": lambda n: Instrument(n, f"{W}/Strings/Cello Section/susvib/*.wav", hold=True, rise=.35, fall=.9, high=5000, layers=(0,)),
    "viyola": lambda n: Instrument(n, f"{W}/Strings/Viola Section/susvib/*.wav", hold=True, rise=.4, fall=1.0, high=6000, layers=(0,)),
    "keman": lambda n: Instrument(n, f"{W}/Strings/Violin Section/susVib/*.wav", hold=True, rise=.45, fall=1.1, high=6500, layers=(0,)),
    "bas": lambda n: Instrument(n, f"{W}/Strings/Solo Contrabass/SusVib/*.wav", hold=True, rise=.3, fall=.8, high=2500, layers=(0,)),
    "yaysaz": lambda n: Instrument(n, f"{C}/Zithers/Psaltery*/LongBow/*.wav", hold=True, rise=.12, fall=.9, high=7000),
    # breath
    "kaval": lambda n: Instrument(n, f"{A}/Baroque Tenor Recorder/SusVib/*.wav", hold=True, rise=.03, fall=.16, high=9000),
    "kalinkaval": lambda n: Instrument(n, f"{A}/Baroque Bass Recorder/SusVib/*.wav", hold=True, rise=.04, fall=.2, high=8000),
    "incekaval": lambda n: Instrument(n, f"{A}/Baroque Alto Recorder/SusVib/*.wav", hold=True, rise=.025, fall=.14, high=9000),
    "duduk": lambda n: Instrument(n, f"{A}/Baroque Soprano Recorder/Sustain/*.wav", hold=True, rise=.02, fall=.12, high=9000),
    "okarina": lambda n: Instrument(n, f"{A}/Ocarina, Typical/Sustains/SusVib/*.wav", hold=True, rise=.03, fall=.18, high=9000),
    "flut": lambda n: Instrument(n, f"{W}/Woodwinds/Flute/susvib/*.wav", hold=True, rise=.06, fall=.22, high=9000),
    "klarnet": lambda n: Instrument(n, f"{W}/Woodwinds/Clarinet/susLong/*.wav", hold=True, rise=.06, fall=.22, high=6500, layers=(0, 1)),
    "obua": lambda n: Instrument(n, f"{W}/Woodwinds/Oboe/Vib/*.wav", hold=True, rise=.05, fall=.2, high=6000, layers=(0,)),
    "fagot": lambda n: Instrument(n, f"{W}/Woodwinds/Bassoon/vib/*.wav", hold=True, rise=.05, fall=.2, high=4500, layers=(0,)),
    "boru": lambda n: Instrument(n, f"{W}/Brass/F Horn/sus/*.wav", hold=True, rise=.12, fall=.5, high=3500, layers=(0, 1)),
    "org": lambda n: Instrument(n, f"{A}/Renaissance Organ/8'/*.wav", hold=True, rise=.5, fall=1.0, high=2600),
    # glass, metal, wood
    "cam": lambda n: Instrument(n, f"{V}/Idiophones/Friction Idiophones/Wine Glasses/Sustains/Slow/*.wav", hold=True, rise=.9, fall=1.6, high=7000),
    "cancubuk": lambda n: Instrument(n, f"{I}/Hand Chimes/sus*.wav", fall=1.5, high=9000),
    "titresim": lambda n: Instrument(n, f"{I}/Vibraphone/Bowed/*.wav", hold=True, rise=.4, fall=1.6, high=7000),
    "yumusak": lambda n: Instrument(n, f"{I}/Vibraphone/Soft Mallets/*.wav", fall=1.4, high=7000),
    "metal": lambda n: Instrument(n, f"{I}/Glockenspiel/*soft*.wav", f"{I}/Glockenspiel/*medium*.wav", fall=1.2, high=11000),
    "kalimba": lambda n: Instrument(n, f"{P}/Kalimba, Tanzania/*.wav", fall=.8, high=8000),
    "dilli": lambda n: Instrument(n, f"{P}/Kalimba, Kenya/*.wav", fall=.8, high=7000),
    "marimba": lambda n: Instrument(n, f"{I}/Marimba/*soft*.wav", f"{I}/Marimba/*med*.wav", fall=.7, high=6000),
    "balafon": lambda n: Instrument(n, f"{I}/Balafon/Soft Mallet/*.wav", fall=.6, high=6000),
    # skins and small things; no pitch, the number shifts them in half tones
    "davul": lambda n: Instrument(n, f"{W}/VSCO 1 Percussion/drums/other/ethnic/giant/hand/*hit_mp*.wav", f"{W}/VSCO 1 Percussion/drums/other/ethnic/giant/hand/*hit_p_*.wav", unpitched=True, fall=.5, high=2500),
    "gurdavul": lambda n: Instrument(n, f"{W}/VSCO 1 Percussion/drums/other/ethnic/giant/mallet/*.wav", unpitched=True, fall=.6, high=2500),
    "tef": lambda n: Instrument(n, f"{M}/Frame Drum/HDrumL_Hit_v2*.wav", unpitched=True, fall=.4, high=5000),
    "boguktef": lambda n: Instrument(n, f"{M}/Frame Drum/HDrumL_HitMuted_v2*.wav", unpitched=True, fall=.3, high=4000),
    "kucuktef": lambda n: Instrument(n, f"{M}/Frame Drum/HDrumS_HitMuted_v2*.wav", unpitched=True, fall=.3, high=6000),
    "darbuka": lambda n: Instrument(n, f"{M}/Darbuka/*.wav", unpitched=True, fall=.3, high=7000),
    "kutuk": lambda n: Instrument(n, f"{I}/Slit Drum/*_v1*.wav", f"{I}/Slit Drum/*_v2*.wav", unpitched=True, fall=.4, high=5000),
    "takoz": lambda n: Instrument(n, f"{I}/Woodblock/*.wav", unpitched=True, fall=.2, high=6000),
    "hisir": lambda n: Instrument(n, f"{I}/Shaker, Small/*.wav", unpitched=True, fall=.1, high=9000, low=900),
    "alkis": lambda n: Instrument(n, f"{I}/Claps/*.wav", unpitched=True, fall=.2, high=7000, low=300),
    "cingirak": lambda n: Instrument(n, f"{I}/Sleigh Bells/*.wav", unpitched=True, fall=.4, high=11000, low=1200),
    "ucgen": lambda n: Instrument(n, f"{I}/Triangles/Triangle1_Hit_v1*.wav", unpitched=True, fall=1.5, high=12000),
    "parmakzil": lambda n: Instrument(n, f"{I}/Finger Cymbals/*.wav", unpitched=True, fall=1.5, high=11000),
    "kabaran": lambda n: Instrument(n, f"{I}/Suspended Cymbal 1/*cresc_4s.wav", f"{I}/Suspended Cymbal 1/*cresc_7.5s.wav", unpitched=True, fall=2, high=9000, low=200),
    "gong": lambda n: Instrument(n, f"{I}/Gong 1/gong_p.wav", f"{I}/Gong 1/gong_2_mp.wav", unpitched=True, fall=2.5, high=5000),
    "caki": lambda n: Instrument(n, f"{I}/Mark Trees/Legacy/*.wav", unpitched=True, fall=1.5, high=11000, low=800),
    "deniz": lambda n: Instrument(n, f"{V}/Membranophones/Other Membranophones/Ocean Drum/*.wav", unpitched=True, fall=3, rise=1.5, high=6000),
    "orsz": lambda n: Instrument(n, f"{I}/Anvil/*_v1*.wav", unpitched=True, fall=1, high=9000),
}
_made = {}
def calgi(name):
    if name not in _made: _made[name] = RACK[name](name)
    return _made[name]

if __name__ == "__main__":
    import os
    for n in RACK:
        try: i = calgi(n)
        except AssertionError as e: print(f"{n:10s} WRONG {e}"); continue
        if i.unpitched: print(f"{n:10s} {len(i.files):3d} files  {os.path.basename(i.files[0][0])}"); continue
        ms = sorted({round(f[1]) for f in i.files}); off = [abs(f[1] - round(f[1])) for f in i.files]
        gap = max([b - a for a, b in zip(ms, ms[1:])] or [0])
        print(f"{n:10s} {len(i.files):3d} files  {ms[0]}..{ms[-1]}  widest gap {gap}  worst tuning {max(off):.2f}  layers {sorted({f[2] for f in i.files})}  {os.path.basename(i.files[0][0])}={i.files[0][1]:.2f}")
