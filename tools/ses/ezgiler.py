"""The music of the valley, composed for this game.  ezgiler.py <folder> [name...]   plays every piece (or the named ones) into wav files.
One theme holds it together: four notes, a b f# e, a breath each (fire, water, earth, air). Every land sings them in its own way; in the Night of the Four Breaths they meet."""
import os, sys
from nota import Parca, melody, beats
from orkestra import loudness, write

# ---- tunes. A bar line is only for the eye.
VADI_A = "A4/1.5 B4/.5 F#4/2 | E4/4 | A4/1.5 B4/.5 D5/2 | B4/1 A4/3 | A4/1.5 B4/.5 F#4/2 | E4/2 D4/1 E4/1 | F#4/1.5 E4/.5 B3/2 | D4/4"
VADI_B = "D5/2 C#5/1 B4/1 | A4/1.5 F#4/.5 A4/2 | G4/2 F#4/1 E4/1 | F#4/4 | D5/1.5 E5/.5 B4/2 | A4/4 | A4/1.5 B4/.5 F#4/1 E4/1 | D4/4"
VA = "Dadd9 G69 Bm7 G69 D/F# A7sus Gmaj7 D"
VB = "G D/F# Em7 Bm7 G69 D/A A7sus Dadd9"
VM = "Bm7 Em9 Gmaj7 D Bm7 Em7 Gmaj7 Bm7"                    # the same tune in the light of autumn

KOR_A = "B3/1 D4/.5 E4/.5 F#4/2 | ~A4/1.5 B4/.5 F#4/1 E4/1 | D4/1 E4/.5 D4/.5 B3/2 | C#4/1.5 D4/.5 ~B3/2 | B3/1 D4/.5 E4/.5 F#4/1.5 A4/.5 | ~B4/2 A4/.5 F#4/.5 E4/1 | D4/1.5 E4/.5 C#4/1 B3/.5 A3/.5 | B3/4"
KOR_B = "F#4/1 B4/1 C#5/.5 D5/1.5 | C#5/.5 B4/.5 A4/1 ~B4/2 | E4/1 G4/.5 A4/.5 B4/1 A4/.5 G4/.5 | ~F#4/4 | G4/1 A4/.5 B4/.5 D5/2 | C#5/1 A4/1 ~F#4/2 | E4/1 F#4/.5 E4/.5 D4/1 C#4/1 | B3/4"
KA, KB = "Bm D/A G F#m7 Bm Em7 A7sus Bm", "Bm7 A Em7 Bm G F#m7 A7sus Bm"
AKAR_A = "B4/2 D5/1 | E5/3 | F#5/2 A5/1 | B5/3 | A5/1 B5/1 F#5/1 | E5/3 | D5/2 E5/1 | B4/3"
AKAR_B = "D5/2 B4/1 | A4/2 F#4/1 | G4/1 A4/1 D5/1 | C#5/3 | B4/2 A4/1 | F#4/2 E4/1 | D4/1 E4/1 G4/1 | E4/3"
AA, AB = "Gmaj7 A/G Bm7 Gmaj7 D/F# Em9 Em7 Gmaj7", "G D/F# Em7 A G D/F# Em7 A7sus"
KAYA_A = "A3/2 B3/1 D4/3 | E4/2 D4/1 B3/3 | A3/2 B3/1 F#4/2 E4/1 | D4/6 | F#4/2 G4/1 A4/3 | B4/2 A4/1 F#4/2 E4/1 | D4/2 E4/1 F#4/2 D4/1 | E4/6"
KAYA_Z = "A3/2 B3/1 D4/3 | E4/2 D4/1 B3/3 | A3/2 B3/1 F#4/2 E4/1 | D4/3 B3/3 | G4/2 F#4/1 E4/3 | F#4/2 E4/1 D4/3 | E4/2 D4/1 B3/2 C#4/1 | D4/6"
KAYA_B = "F#4/3 A4/3 | G4/2 F#4/1 E4/3 | D4/2 E4/1 G4/3 | F#4/6 | B4/3 A4/3 | G4/2 A4/1 F#4/3 | E4/2 F#4/1 G4/2 E4/1 | A4/6"
YA, YZ, YB = "D G A7sus D D/F# G Bm7 A7sus", "D G A7sus Bm7 Em7 Bm7 A7sus D", "D Em7 G D G D/F# Em7 A7sus"
ESIN_A = "E5/3 F#5/.5 E5/.5 | D5/1 B4/1 A4/2 | A4/.5 B4/.5 E5/1 D5/.5 B4/.5 A4/1 | B4/4 | G4/1 A4/.5 B4/.5 D5/2 | E5/1 F#5/.5 E5/.5 C#5/2 | A4/1.5 B4/.5 F#4/1 E4/1 | A4/4"
ESIN_B = "A4/1 E5/3 | F#5/1 E5/.5 C#5/.5 E5/2 | D5/.5 E5/.5 F#5/1 A5/2 | G5/1 F#5/1 E5/2 | A5/1.5 B5/.5 F#5/2 | E5/3 D5/.5 E5/.5 | C#5/1 B4/1 A4/1 B4/1 | A4/4"
EA, EB = "A7sus G D/A Em7 G A7sus D/A A", "A7sus F#m7 D A7sus D A7sus G A"
BAHAR_A = "A4/2 B4/1 | F#4/3 | E4/2 F#4/1 | A4/3 | A4/2 B4/1 | D5/2 C#5/1 | B4/1 A4/1 F#4/1 | E4/3 | A4/2 B4/1 | F#4/3 | E4/2 D4/1 | B3/3 | D4/2 E4/1 | F#4/2 A4/1 | E4/1.5 D4/.5 E4/1 | D4/3"
BAHAR_B = "B4/2 C#5/1 | D5/3 | C#5/2 A4/1 | B4/3 | G4/2 A4/1 | B4/2 D5/1 | C#5/1 B4/1 A4/1 | A4/3 | F#5/2 E5/1 | D5/2 B4/1 | C#5/2 A4/1 | F#4/3 | G4/1 A4/1 B4/1 | A4/2 F#4/1 | E4/3 | E4/2 -/1"
BA, BB = "D Bm7 G69 D/F# D Bm7 Em9 A7sus D/F# Bm7 G69 Gmaj7 Em7 D/A A7sus D", "G Bm7 A G Em7 G A D Bm7 G A D/F# Em7 D/F# A7sus A7sus"
YAZ_A = "F#4/1.5 A4/.5 B4/2 | A4/1 F#4/1 E4/2 | D4/1.5 E4/.5 F#4/1 A4/1 | E4/4 | G4/1.5 A4/.5 B4/1 D5/1 | C#5/1 A4/1 F#4/2 | A4/1.5 B4/.5 F#4/1 E4/1 | D4/4"
YAZ_B = "B4/1.5 A4/.5 B4/1 D5/1 | A4/3 F#4/1 | G4/1.5 F#4/.5 G4/1 B4/1 | F#4/4 | E4/1 F#4/1 G4/1 B4/1 | A4/1.5 G4/.5 F#4/1 D4/1 | E4/1.5 F#4/.5 E4/1 D4/1 | E4/4"
ZA, ZB = "D A/C# Bm7 A7sus G D/F# A7sus D", "G D/F# Em7 Bm7 Em7 D/F# G69 A7sus"
GUZ_B = "D5/1.5 C#5/.5 B4/2 | F#4/3 A4/1 | G4/1.5 F#4/.5 E4/1 G4/1 | F#4/4 | B4/1.5 C#5/.5 D5/1 F#5/1 | E5/1.5 D5/.5 C#5/2 | B4/1 A4/1 G4/.5 F#4/.5 E4/1 | F#4/4"
GB = "Bm7 D/F# Em7 Bm G A Em7 F#m7"
GECE_A = "F#4/2 E4/1 | D4/3 | B3/2 D4/1 | A3/3 | B3/2 D4/1 | E4/2 F#4/1 | E4/3 | A3/2 -/1 | F#4/2 G4/1 | A4/3 | A4/1 B4/1 F#4/1 | E4/3 | D4/2 B3/1 | A3/2 D4/1 | E4/1.5 F#4/.5 E4/1 | D4/3"
NA = "D Bm7 G D/F# G Em7 A7sus A7sus D/F# D D/F# A7sus G D/A A7sus D"

PIECES = {}
def piece(f): PIECES[f.__name__] = f; return f

# ---------------------------------------------------------------- the beginning
@piece
def baslik():
    p = Parca(56, room=5, seed=3)
    # Four peoples, a note each, before anybody plays a tune.
    p.ez("titrek", 0, "A3+A4/4", .5, space=.45).ez("arp", 0, "A2/4", .35, "renk", space=.5)
    p.ez("cam", 1, "B4/4", .5, space=.5, db=-3).ez("cancubuk", 1, "B4/4", .45, "renk", space=.5)
    p.ez("marimba", 2, "F#3+F#4/4", .5, space=.4).ez("gurdavul", 2, "D4/4", .3, "vur", space=.5)
    p.ez("okarina", 3, "E5/4", .5, space=.55, db=-3).ez("metal", 3, "E6/4", .3, "renk", space=.6)
    p.yay(["cello", "viyola"], 1, "G Bm7 A7sus Dadd9 G69 Bm7 A7sus", lo=43, hi=67, n=3, vel=.3, swell=.2)
    p.arp("arp", 4, "Dadd9 G69 Bm7 A7sus", "0 1 2 3 4 3 2 1", .5, lo=50, hi=74, vel=.35, pan=-.25)
    p.ez("arp", 4, "A5/1.5 B5/.5 F#5/2 | E5/4 | A5/1.5 B5/.5 D6/2 | B5/1 A5/3", .4, "es", pan=.2, space=.45)
    for bar, tune, ch in ((8, VADI_A, VA), (16, VADI_B, VB), (24, VADI_A, VA)):
        p.arp("arp", bar, ch, "0 1 2 3 4 3 2 1", .5, lo=50, hi=74, vel=.36, pan=-.25)
        p.yay(["cello", "viyola", "keman"], bar, ch, lo=48, hi=74, n=4, vel=.45, swell=.08)
        p.bas("bas", bar, ch, lo=33, vel=.42)
    p.ez("flut", 8, VADI_A, .5, pan=.1, space=.4)
    p.ez("klarnet", 16, VADI_B, .5, up=-12, pan=-.1, space=.38).ez("arp", 16, VADI_B, .3, "es", up=12, pan=.3, space=.5, db=-3)
    p.ez("keman", 24, VADI_A, .5, pan=.05, space=.45).ez("kaval", 24, VADI_A, .45, "es", third=-2, pan=-.2, space=.4)
    p.ez("boru", 28, "D4/4 | A3/4 | B3/4 | A3/4", .4, "renk", space=.55)
    p.ez("arp", 24, "A5/4 | B5/4 | F#5/4 | E5/4", .35, "renk", space=.55, pan=.3)
    p.yay(["cello", "viyola"], 32, "G69 Gmaj9 Dadd9 Dadd9", lo=45, hi=69, n=4, vel=.38, swell=-.12)
    p.ez("okarina", 32, "E5/4", .4, space=.6, db=-4).ez("marimba", 33, "F#3+F#4/4", .42, space=.5).ez("cancubuk", 34, "B4/4", .4, space=.55).ez("titrek", 35, "A3+A4/4", .42, space=.5)
    p.slow = [(124, 144, .72)]
    return p.play(-19, 9)

# ---------------------------------------------------------------- the fire folk: a plucked string, a muffled drum, patience
@piece
def kor_gunduz():
    p = Parca(66, room=3.2, seed=11)
    kalp = "o..o.... o......."                                   # the heart of the forge
    p.vur("boguktef", 0, kalp, times=23, vel=.42, space=.3).bas("cello", 0, "Bm Bm Bm Bm", lo=35, vel=.35, db=-2)
    p.ez("ince", 2, "B3/1 F#3/1 B3/2 | A3/1 F#3/1 B3/2", .4, "es", pan=.25)
    p.ez("tel", 4, KOR_A, .5, pan=-.12, space=.3).bas("cello", 4, KA, lo=35, vel=.38)
    p.arp("ince", 4, KA, "0 - 2 - 1 - 2 -", .5, lo=52, hi=69, n=3, vel=.3, pan=.3, db=-2)
    p.ez("tel", 12, KOR_A, .53, pan=-.12, space=.3).ez("kalinkaval", 12, KOR_A.replace("~", ""), .42, "es", third=-2, pan=.2, space=.42)
    p.yay(["cello", "viyola"], 12, KA, lo=47, hi=66, n=3, vel=.4).bas("kontra", 12, KA, "1/2.5 5/1.5", lo=35, vel=.4)
    p.arp("ince", 12, KA, "0 - 2 1 - 2 1 -", .5, lo=52, hi=69, n=3, vel=.3, pan=.3, db=-2)
    # Between the tunes: only wood, breath and the theme from far away.
    p.yay(["cello", "viyola"], 20, "G Em7 Bm Bm", lo=47, hi=66, n=3, vel=.36).ez("kalinkaval", 20, "-/2 A4/1.5 B4/.5 | F#4/2 E4/2 | -/2 A4/1.5 B4/.5 | F#4/4", .4, "es", pan=.15, space=.6)
    p.ez("tel", 20, "G3+D4/4 | E3+B3/4 | B2+F#3/4 | B3/2 F#3/2", .4, "renk", pan=-.2)
    p.ez("tel", 24, KOR_B, .55, pan=-.12, space=.3).yay(["cello", "viyola"], 24, KB, lo=47, hi=67, n=3, vel=.44, swell=.06)
    p.bas("kontra", 24, KB, "1/1.5 5/1 8/1.5", lo=35, vel=.42).arp("ince", 24, KB, "0 1 2 1", .5, lo=54, hi=71, n=3, vel=.32, pan=.3)
    p.vur("davul", 24, "x....... o.....o.", times=4, vel=.4, space=.35, db=-2)
    p.ez("cello", 32, KOR_A.replace("~", ""), .5, up=-12, pan=.05, space=.4).arp("tel", 32, KA, "0 2 1 3 2 1 3 2", .5, lo=54, hi=74, vel=.36, pan=-.2)
    p.yay("viyola", 32, KA, lo=57, hi=71, n=2, vel=.34).bas("kontra", 32, KA, "1/2.5 5/1.5", lo=35, vel=.4)
    p.yay(["cello", "viyola"], 40, "G Em7 Bm7 G Bm Bm", lo=45, hi=66, n=3, vel=.38, swell=-.1)
    p.ez("titrek", 40, "~A4/1.5 B4/.5 F#4/2 | E4/4 | ~A3/1.5 B3/.5 F#3/2 | D3/4 | B2+F#3/4 | B3/4", .45, pan=-.1, space=.45)
    p.slow = [(168, 184, .75)]
    return p.play()
@piece
def kor_gece():
    p = Parca(50, room=4.2, dark=1.3, seed=12)
    c1, c2 = "Bm7 G Em7 F#m7 Bm7 G A7sus Bm", "G A Bm7 Bm7 Em7 G F#m7 Bm"
    p.yay(["bas", "cello"], 0, "Bm Bm", each=2, lo=35, hi=57, n=2, vel=.3)
    for bar, c in ((4, c1), (12, c2), (20, c1), (28, "G Em7 Bm7 G Bm Bm")): p.yay(["cello", "viyola"], bar, c, lo=43, hi=64, n=3, vel=.36, db=-1)
    p.vur("boguktef", 2, "o.......", times=30, vel=.35, space=.4, db=-2)
    p.ez("titrek", 1, "F#3/2 B3/2 | -/4 | ~A3/2 B3/2", .4, pan=-.15, space=.45)
    p.ez("kalinkaval", 4, "F#4/3 E4/1 | D4/2 B3/2 | E4/1 G4/1 F#4/1 E4/1 | F#4/4 | A4/1.5 B4/.5 F#4/2 | E4/2 D4/2 | E4/1.5 D4/.5 A3/2 | B3/4", .48, pan=.1, space=.45)
    p.arp("ince", 4, c1, "0 - - 2 - 1 - -", .5, lo=50, hi=66, n=3, vel=.28, pan=.3, skip=.15)
    p.ez("titrek", 12, "B3/1 D4/1 G4/2 | E4/2 C#4/2 | ~D4/3 B3/1 | F#3/4 | G3/1 B3/1 E4/2 | D4/2 B3/2 | ~A3/1.5 B3/.5 F#3/2 | B2/4", .5, pan=-.12, space=.4)
    p.ez("cello", 20, "F#4/3 E4/1 | D4/2 B3/2 | E4/1 G4/1 F#4/1 E4/1 | F#4/4 | A4/1.5 B4/.5 F#4/2 | E4/2 D4/2 | E4/1.5 D4/.5 A3/2 | B3/4", .45, pan=.05, space=.45)
    p.arp("tel", 20, c1, "0 - 2 - 1 - 3 -", .5, lo=52, hi=71, vel=.28, pan=-.25, skip=.1)
    p.ez("titrek", 28, "-/4 | A3/1.5 B3/.5 F#3/2 | E3/4 | -/4 | ~A4/1.5 B4/.5 F#4/2 | B2+F#3+B3/4", .42, pan=-.1, space=.55)
    p.slow = [(124, 136, .72)]
    return p.play(-20, 9)

# ---------------------------------------------------------------- the water folk: glass, deep breath, long waves
@piece
def akar_gunduz():
    p = Parca(76, 3, room=4.8, seed=21)
    p.yay(["cam"], 0, "Gmaj7 A/G Bm7 Gmaj7", each=2, lo=66, hi=81, n=2, vel=.35, space=.5)
    dalga = "0 1 2 3 4 3"                                        # a wave that comes and goes
    p.arp("arp", 0, "Gmaj7 Gmaj7 A/G A/G Bm7 Bm7 Gmaj7 Gmaj7", dalga, .5, lo=50, hi=74, vel=.34, pan=-.2, space=.4)
    p.ez("kalinkaval", 8, AKAR_A, .5, up=-12, pan=.1, space=.45)
    p.ez("kalinkaval", 16, AKAR_A, .52, up=-12, pan=.1, space=.45).ez("cancubuk", 16, "B4/3 | E5/3 | F#5/3 | B5/3 | F#5/3 | E5/3 | D5/3 | B4/3", .35, "renk", pan=.3, space=.55)
    p.ez("kaval", 24, AKAR_B, .5, pan=-.05, space=.42)
    p.ez("cancubuk", 32, "A4/1 B4/1 F#4/1 | E4/3 | A5/1 B5/1 F#5/1 | E5/3 | A4/1 B4/1 F#5/1 | E5/3 | D5/3 | B4/3", .42, pan=.2, space=.55)
    p.ez("kaval", 40, AKAR_A, .52, pan=.05, space=.42).ez("kalinkaval", 40, AKAR_A, .42, "es", up=-12, third=2, pan=-.2, space=.45)
    p.ez("kaval", 48, AKAR_B, .5, pan=.05, space=.42).ez("kalinkaval", 48, AKAR_B, .4, "es", third=-2, pan=-.2, space=.45)
    p.ez("kalinkaval", 56, "A4/1 B4/1 F#4/1 | E4/3 | D4/2 E4/1 | B3/3", .45, pan=.1, space=.5)
    for bar, c in ((8, AA), (16, AA), (24, AB), (32, "D/F# Em9 Bm7 A/G D/F# Em9 G G"), (40, AA), (48, AB), (56, "D/F# Em9 Em7 Gmaj7 Gmaj7 Gmaj7")):
        p.arp("arp", bar, c, dalga, .5, lo=50, hi=74, vel=.36 if bar < 56 else .3, pan=-.2, space=.4)
        p.yay(["titresim", "cam"], bar, c, lo=59, hi=79, n=2, vel=.36, space=.55, db=-1)
        if bar >= 16: p.yay(["cello", "viyola"], bar, c, lo=43, hi=62, n=2, vel=.36)
        if bar >= 16: p.bas("bas", bar, c, lo=31, vel=.34, db=-1)
    p.vur("deniz", 0, "o" + "." * 47, times=4, vel=.4, space=.4, db=-6)
    p.slow = [(168, 186, .75)]
    return p.play(-19.5, 9)
@piece
def akar_gece():
    p = Parca(44, room=6.5, dark=1.1, seed=22)
    # Northern lights: hardly a tune, only colours that change places.
    c = "Gmaj9 Em9 Bm7 A/G Gmaj9 D/F# Em9 A7sus Gmaj9 Bm7 Em9 Gmaj7 D/F# A/G Gmaj9 Gmaj9"
    p.yay(["titresim", "cam"], 0, c, each=2, lo=59, hi=81, n=3, vel=.42, space=.6, role="ezgi", db=-3)
    p.yay(["cello", "viyola"], 2, " ".join(c.split()[1:]), each=2, lo=43, hi=64, n=3, vel=.3, db=-1).bas("bas", 2, " ".join(c.split()[1:]), each=2, lo=31, vel=.3, db=-2)
    p.ez("boru", 5, "A3/3 B3/1 | F#3/4 | E3/4", .4, "es", space=.65).ez("boru", 21, "D4/3 B3/1 | A3/4 | F#3/4", .4, "es", space=.65)
    p.ez("cancubuk", 2, "-/2 B4/2 | -/3 F#5/1 | E5/4 | -/4 | -/2 A4/1 B4/1 | F#5/4 | -/2 E5/2 | -/4 | D5/1 E5/1 B4/2 | -/4 | -/2 F#5/2 | A5/4 | -/4 | -/2 A4/1 B4/1 | F#4/2 E4/2 | -/4 | -/2 B5/2 | F#5/4 | -/4 | E5/1 D5/1 B4/2 | -/4 | -/2 A4/1 B4/1 | F#5/2 E5/2 | -/4 | -/2 D5/2 | B4/4", .4, "es", pan=.2, space=.6)
    p.ez("kalinkaval", 12, "D4/2 E4/2 | F#4/4 | -/4 | A4/2 B4/2 | F#4/4 | E4/4", .4, "es", pan=-.1, space=.6, db=1)
    p.ez("kalinkaval", 26, "A4/3 B4/1 | F#4/4 | E4/4 | -/4 | D4/4", .4, "es", pan=-.1, space=.6, db=1)
    p.arp("arp", 8, " ".join(c.split()[4:]), "0 - - 2 - - 1 - - 3 - - 4 - - -", .5, each=2, lo=55, hi=79, vel=.28, pan=-.3, space=.55, skip=.12)
    p.vur("deniz", 0, "o" + "." * 31, times=4, vel=.4, space=.5, db=-6)
    p.slow = [(116, 128, .75)]
    return p.play(-21, 11)

# ---------------------------------------------------------------- the earth folk: wood, big skins, a table for everybody
@piece
def kaya_gunduz():
    p = Parca(186, 6, room=2.6, sway=.025, seed=31)                    # the beat is an eighth: two slow steps in a bar
    zemin = "0 - 2 1 - 2"
    p.arp("marimba", 0, "D D D D", zemin, 1, lo=50, hi=66, n=3, vel=.4, pan=.2, space=.22).vur("davul", 2, "x..o.. x..o.o", 1, times=1, vel=.42, space=.25)
    form = ((4, KAYA_A, YA), (12, KAYA_Z, YZ), (20, KAYA_B, YB), (28, KAYA_Z, YZ), (40, KAYA_A, YA), (48, KAYA_B, YB), (56, KAYA_Z, YZ))
    for bar, _, c in form:
        p.arp("marimba", bar, c, zemin, 1, lo=50, hi=67, n=3, vel=.4, pan=.22, space=.22)
        p.bas("kontra", bar, c, "1/3 5/3", lo=33, vel=.48, space=.15).vur("davul", bar, "x..o.. x..o.o", 1, times=4, vel=.42, space=.25)
        if bar >= 12: p.vur("hisir", bar, "o.oo.o", 1, times=8, vel=.4, pan=-.35, space=.2, db=-9)
        if bar >= 20: p.yay(["cello", "viyola"], bar, c, lo=47, hi=64, n=3, vel=.36, db=-2)
    p.ez("klarnet", 4, KAYA_A, .52, pan=-.1, space=.28).ez("klarnet", 12, KAYA_Z, .54, pan=-.1, space=.28)
    p.ez("fagot", 12, KAYA_Z, .42, "es", third=-5, pan=.15, space=.28)
    p.ez("fagot", 20, KAYA_B, .52, up=-12, pan=.1, space=.3).ez("balafon", 20, KAYA_B, .4, "es", pan=-.25, space=.3)
    p.ez("klarnet", 28, KAYA_Z, .54, pan=-.1, space=.28).ez("kaval", 28, KAYA_Z, .42, "es", up=12, pan=.15, space=.32)
    # The table is being laid: only skins and wood, and somebody who hums the theme.
    p.vur("davul", 36, "x..o.o x..o.o", 1, times=2, vel=.46, space=.25).vur("kutuk", 36, "..x..x .xx..x", 1, times=2, vel=.38, pan=.3, space=.25).arp("marimba", 36, "D G A7sus D", zemin, 1, lo=50, hi=66, n=3, vel=.42, pan=.22, space=.22)
    p.ez("fagot", 36, "A3/2 B3/1 F#3/3 | E3/6 | A3/2 B3/1 F#3/2 E3/1 | D3/6", .46, pan=.1, space=.3)
    p.ez("balafon", 40, KAYA_A, .46, up=12, pan=-.2, space=.28).ez("klarnet", 40, KAYA_A, .46, "es", pan=.05, space=.3)
    p.ez("boru", 48, KAYA_B, .46, up=-12, pan=0, space=.4).ez("klarnet", 48, KAYA_B, .42, "es", third=2, pan=-.15, space=.3)
    p.ez("klarnet", 56, KAYA_Z, .56, pan=-.1, space=.28).ez("fagot", 56, KAYA_Z, .46, "es", third=-5, pan=.15, space=.28)
    p.arp("marimba", 64, "G D G D", zemin, 1, lo=50, hi=66, n=3, vel=.36, pan=.22, space=.25).bas("kontra", 64, "G D G D D", lo=33, vel=.42).yay(["cello", "viyola"], 64, "G D G D D", lo=45, hi=64, n=3, vel=.34)
    p.ez("klarnet", 64, "A4/2 B4/1 F#4/3 | E4/3 -/3 | A3/2 B3/1 F#3/3 | D3/6 | D3+A3/6", .44, pan=-.05, space=.35)
    p.slow = [(396, 414, .7)]
    return p.play(-19, 6)
@piece
def kaya_gece():
    p = Parca(54, room=3.8, dark=1.3, seed=32)
    c1, c2 = "D G Bm7 A7sus G D/F# Em7 A7sus", "G D/F# Em7 Bm7 G D/A A7sus D"
    p.arp("dilli", 0, "D G D G", "0 2 1 3 2 1 3 2", .5, lo=59, hi=78, vel=.36, pan=.15, space=.32)
    for bar, c in ((4, c1), (12, c2), (20, c1), (28, c2)):
        p.arp("dilli", bar, c, "0 2 1 3 2 1 3 2" if bar != 20 else "0 - 1 - 2 - 1 -", .5, lo=59, hi=78, vel=.34, pan=.2, space=.32, skip=.06)
        p.bas("kontra", bar, c, "1/3 5/1", lo=33, vel=.42, space=.25)
        if bar > 4: p.yay(["cello", "viyola"], bar, c, lo=45, hi=64, n=3, vel=.34)
    p.vur("davul", 4, "o....... ......o.", times=16, vel=.36, space=.35, db=-2)
    t1 = "F#3/3 A3/1 | B3/3 A3/1 | D4/2 B3/2 | A3/4 | B3/1 D4/1 E4/2 | D4/1 A3/1 F#3/2 | G3/2 E3/2 | A3/4"
    t2 = "B3/1.5 D4/.5 B3/2 | A3/1.5 B3/.5 F#3/2 | E3/2 G3/2 | F#3/4 | G3/1 B3/1 D4/2 | A3/1.5 B3/.5 F#3/1 D3/1 | E3/2 A3/2 | D3/4"
    p.ez("fagot", 4, t1, .46, pan=-.1, space=.38).ez("cello", 12, t2, .46, pan=.05, space=.4)
    p.ez("kalinkaval", 20, t1, .46, up=12, pan=-.1, space=.45).ez("fagot", 28, t2, .46, pan=-.1, space=.38).ez("cello", 28, t2, .36, "es", third=2, pan=.15, space=.42)
    p.arp("dilli", 36, "G D G D", "0 2 1 3 2 1 3 2", .5, lo=59, hi=78, vel=.3, pan=.15, space=.38).yay(["cello", "viyola"], 36, "G D G Dadd9", lo=45, hi=64, n=3, vel=.32, swell=-.08).bas("kontra", 36, "G D G D", lo=33, vel=.36)
    p.ez("fagot", 36, "-/4 | A3/1.5 B3/.5 F#3/2 | E3/4 | D3/4", .4, pan=-.1, space=.45)
    p.slow = [(148, 160, .72)]
    return p.play(-20, 8)

# ---------------------------------------------------------------- the air folk: whistle, small bells, a tune that forgets where it was going
@piece
def esin_gunduz():
    p = Parca(70, room=4.4, sway=.06, seed=41)
    p.yay(["org", "keman"], 0, "A5 Asus2 G A5", lo=57, hi=76, n=3, vel=.3, space=.5, db=-2)
    p.ez("okarina", 1, "-/2 A4/.5 B4/.5 E5/1 | F#5/.5 E5/.5 C#5/3 | A4/1.5 B4/.5 A4/2", .42, pan=.25, space=.6, db=-3)
    p.vur("parmakzil", 0, "o......." + "........", times=4, vel=.35, pan=.4, space=.6, db=-3)
    for bar, c in ((4, EA), (12, EA), (20, EB), (32, EA), (40, EB)):
        p.yay(["viyola", "keman", "org"], bar, c, lo=54, hi=76, n=3, vel=.34, space=.5, db=-1)
        p.arp("cimbiz", bar, c, "0 2 1 3 - 2 1 -" if bar != 4 else "0 - 2 - 1 - - -", .5, lo=70, hi=88, vel=.32, pan=-.3, space=.42, db=-2)
        if bar >= 12: p.bas("kontra", bar, c, "1/2.5 5/1.5", lo=33, vel=.38, space=.25)
    p.ez("incekaval", 4, ESIN_A, .5, pan=.08, space=.42).ez("incekaval", 12, ESIN_A, .52, pan=.08, space=.42)
    p.ez("cancubuk", 12, "E5/4 | D5/4 | A4/4 | B4/4 | D5/4 | E5/4 | F#5/4 | A5/4", .32, "renk", pan=.35, space=.55)
    p.ez("okarina", 20, ESIN_B, .52, pan=.05, space=.42)
    # The wind takes the word away in the middle of the sentence.
    p.yay(["org", "keman"], 28, "D/A A7sus G A", lo=57, hi=76, n=3, vel=.3, space=.55, db=-2).ez("flut", 28, "A4/1.5 B4/.5 F#4/2 | E4/4", .44, pan=-.2, space=.5).ez("okarina", 30, "A5/1.5 B5/.5 F#5/2 | E5/4", .42, pan=.35, space=.65, db=-3)
    p.vur("caki", 28, "o......." + "."*24, times=1, vel=.35, space=.55, db=-4)
    p.ez("flut", 32, ESIN_A, .52, pan=0, space=.4).ez("okarina", 32, ESIN_A, .4, "es", third=2, pan=.25, space=.48)
    p.ez("incekaval", 40, ESIN_B, .54, pan=.05, space=.42).ez("flut", 40, ESIN_B, .42, "es", third=-2, pan=-.2, space=.45)
    p.vur("cingirak", 20, "o...o...", times=8, vel=.3, pan=.3, space=.4, db=-10).vur("cingirak", 40, "o...o...", times=8, vel=.3, pan=.3, space=.4, db=-10)
    p.yay(["org", "keman"], 48, "D/A G A7sus A5", lo=57, hi=76, n=3, vel=.3, space=.55, db=-2).ez("okarina", 48, "A4/1.5 B4/.5 F#5/2 | E5/4 | -/2 A4/.5 B4/.5 E5/1 | A5/4", .42, pan=.2, space=.6)
    p.slow = [(196, 208, .75)]
    return p.play(-19.5, 9)
@piece
def esin_gece():
    p = Parca(46, room=6, seed=42)
    c1, c2 = "A7sus G D/A Em9 G D/F# Em7 A7sus", "D/F# G Bm7 A7sus G Em9 A7sus A5"
    p.yay(["org", "viyola"], 0, "A5 A5", each=2, lo=52, hi=70, n=2, vel=.3, space=.5)
    for bar, c in ((4, c1), (12, c2), (20, c1), (28, "G D/A A5 A5")): p.yay(["org", "viyola", "keman"], bar, c, lo=52, hi=74, n=3, vel=.32, space=.52, db=-1)
    p.vur("parmakzil", 2, "o......." * 2, times=15, vel=.32, pan=.4, space=.65, db=-3)
    p.ez("yaysaz", 4, "E5/3 D5/1 | B4/4 | A4/1 B4/1 E5/2 | D5/2 B4/2 | D5/3 E5/1 | F#5/2 A5/2 | G5/1 F#5/1 E5/2 | E5/4", .42, pan=.05, space=.5)
    p.ez("cancubuk", 12, "A4/1.5 B4/.5 F#5/2 | -/4 | D5/1 F#5/1 A5/2 | E5/4 | D5/2 B4/2 | -/2 G4/1 B4/1 | E5/3 D5/1 | A4/4", .42, pan=-.15, space=.55)
    p.ez("kaval", 12, "-/4 | D5/1.5 E5/.5 B4/2 | -/4 | A4/4 | -/4 | B4/2 F#4/2 | E4/4 | -/4", .38, "es", pan=.35, space=.7)
    p.ez("yaysaz", 20, "E5/3 D5/1 | B4/4 | A4/1 B4/1 E5/2 | D5/2 B4/2 | D5/3 E5/1 | F#5/2 A5/2 | A5/1.5 B5/.5 F#5/2 | E5/4", .44, pan=.05, space=.5)
    p.arp("arp", 20, c1, "0 - 1 - 2 - 3 -", .5, lo=57, hi=78, vel=.28, pan=-.3, space=.5, skip=.1)
    p.ez("okarina", 28, "-/4 | A4/1.5 B4/.5 F#5/2 | E5/4 | A4/4", .38, pan=.2, space=.68)
    p.slow = [(118, 128, .75)]
    return p.play(-20.5, 10)

# ---------------------------------------------------------------- the meadow that belongs to everybody
@piece
def ortak_ilkbahar():
    p = Parca(88, 3, room=3.2, seed=51)
    dal = "0 2 1 3 2 1"
    p.arp("arp", 0, "D G D/F# A7sus D G A7sus A7sus", dal, .5, lo=54, hi=76, vel=.36, pan=-.22, space=.34)
    for bar, c, tune in ((8, BA, 0), (24, BB, 1), (40, BA, 2), (64, BA, 3)):
        p.arp("arp", bar, c, dal, .5, lo=54, hi=76, vel=.36, pan=-.22, space=.34).bas("cellopiz", bar, c, "1/1 5/2" if tune else "1/3", lo=38, vel=.42, space=.2)
        if tune: p.yay(["cello", "viyola", "keman"], bar, c, lo=50, hi=71, n=3, vel=.36)
        if tune in (1, 3): p.vur("kucuktef", bar, "o.....", times=16, vel=.3, pan=.2, space=.3, db=-7)
    p.ez("flut", 8, BAHAR_A, .52, pan=.08, space=.34)
    p.ez("klarnet", 24, BAHAR_B, .52, pan=-.05, space=.32).ez("metal", 24, BAHAR_B, .28, "renk", up=12, pan=.35, space=.5, db=-3)
    p.ez("flut", 40, BAHAR_A, .52, pan=.08, space=.34).ez("klarnet", 40, BAHAR_A, .42, "es", third=-2, pan=-.18, space=.34)
    p.arp("arp", 56, "G D/F# Em7 D G D/F# A7sus A7sus", dal, .5, lo=54, hi=76, vel=.36, pan=-.22, space=.34).yay(["cello", "viyola"], 56, "G D/F# Em7 D G D/F# A7sus A7sus", lo=50, hi=69, n=3, vel=.36)
    p.ez("kaval", 56, "B4/2 D5/1 | A4/3 | G4/1 A4/1 B4/1 | F#4/3 | B4/2 D5/1 | A4/1 B4/1 F#4/1 | E4/3 | -/3", .48, pan=.2, space=.4)
    p.ez("keman", 64, BAHAR_A, .46, pan=.05, space=.42).ez("flut", 64, BAHAR_A, .44, "es", third=2, pan=.2, space=.36)
    p.arp("arp", 80, "G D/F# G D D D", dal, .5, lo=54, hi=76, vel=.3, pan=-.22, space=.4).yay(["cello", "viyola"], 80, "G D/F# G D D D", lo=50, hi=69, n=3, vel=.32, swell=-.08)
    p.ez("flut", 80, "A4/2 B4/1 | F#4/3 | E4/3 | D4/3 | -/3 | A5/3", .42, pan=.08, space=.45)
    p.slow = [(240, 258, .72)]
    return p.play(-19, 6)
@piece
def ortak_yaz():
    p = Parca(74, room=2.8, sway=.04, seed=52)
    sal = "0 - 2 1 - 2 1 2"
    p.arp("ince", 0, "D D G D", sal, .5, lo=54, hi=71, n=3, vel=.38, pan=-.25, space=.25).bas("kontra", 2, "G D", "1/2 5/2", lo=33, vel=.42, space=.15)
    for bar, c in ((4, ZA), (12, ZB), (20, ZA), (32, ZB), (40, ZA)):
        p.arp("ince", bar, c, sal, .5, lo=54, hi=71, n=3, vel=.36, pan=-.25, space=.25).bas("kontra", bar, c, "1/1.5 5/1 8/1.5", lo=33, vel=.44, space=.15)
        p.vur("boguktef", bar, "x...o.o.", times=8, vel=.34, space=.25, db=-3)
        if bar >= 12: p.arp("marimba", bar, c, "- - 1 - - 2 - -", .5, lo=57, hi=74, n=3, vel=.32, pan=.3, space=.28, db=-2).vur("hisir", bar, "..o...o.", times=8, vel=.3, pan=.35, space=.2, db=-10)
        if bar >= 20: p.yay(["cello", "viyola"], bar, c, lo=48, hi=66, n=3, vel=.34, db=-1)
    p.ez("klarnet", 4, YAZ_A, .52, pan=.05, space=.28).ez("kaval", 12, YAZ_B, .52, up=0, pan=.12, space=.34)
    p.ez("klarnet", 20, YAZ_A, .54, pan=.05, space=.28).ez("kaval", 20, YAZ_A, .42, "es", third=2, pan=.25, space=.34)
    p.arp("ince", 28, "G A Bm7 A7sus", sal, .5, lo=54, hi=71, n=3, vel=.34, pan=-.25, space=.28).yay(["cello", "viyola"], 28, "G A Bm7 A7sus", lo=48, hi=66, n=3, vel=.34).ez("yumusak", 28, "A4/1.5 B4/.5 F#4/2 | E4/4 | D5/1.5 E5/.5 B4/2 | A4/4", .44, pan=.2, space=.42)
    p.ez("cello", 32, YAZ_B, .5, up=-12, pan=0, space=.36).ez("kaval", 32, YAZ_B, .4, "es", pan=.25, space=.36, db=-2)
    p.ez("klarnet", 40, YAZ_A, .54, pan=.05, space=.28).ez("marimba", 40, YAZ_A, .38, "es", pan=.3, space=.3)
    p.arp("ince", 48, "G D G D", sal, .5, lo=54, hi=71, n=3, vel=.3, pan=-.25, space=.3).bas("kontra", 48, "G D G D", lo=33, vel=.38).ez("klarnet", 48, "A4/1.5 B4/.5 F#4/2 | -/4 | G4/1 F#4/1 E4/2 | D4/4", .44, pan=.05, space=.36)
    p.slow = [(192, 208, .72)]
    return p.play(-19, 6)
@piece
def ortak_sonbahar():
    p = Parca(60, room=3.6, dark=1.15, seed=53)
    p.arp("piyano", 0, "Bm7 G Em7 F#m7", "0 1 2 3 2 1 2 1", .5, lo=47, hi=69, vel=.38, pan=-.12, space=.3)
    for bar, c in ((4, VM), (12, GB), (20, VM), (28, GB), (36, VM)):
        p.arp("piyano", bar, c, "0 1 2 3 2 1 2 1" if bar != 12 else "0 2 1 3 2 1 3 2", .5, lo=47, hi=69, vel=.36, pan=-.12, space=.3)
        p.bas("cellopiz" if bar == 4 else "bas", bar, c, lo=35, vel=.38)
        if bar >= 12: p.yay(["cello", "viyola"], bar, c, lo=48, hi=67, n=3, vel=.36, db=0 if bar >= 28 else -2)
    p.ez("klarnet", 4, VADI_A, .5, pan=.1, space=.32).ez("cello", 12, GUZ_B, .5, up=-12, pan=.05, space=.38)
    p.ez("klarnet", 20, VADI_A, .52, pan=.1, space=.32).ez("cello", 20, VADI_A, .4, "es", up=-12, third=2, pan=-.15, space=.38)
    p.ez("obua", 28, GUZ_B, .46, pan=.05, space=.38, db=-2).ez("arp", 28, GB.replace("Bm7 D/F# Em7 Bm G A Em7 F#m7", "D5/4 | F#5/4 | G5/4 | F#5/4 | B5/4 | E5/4 | B4/4 | A4/4"), .3, "renk", pan=.3, space=.45)
    p.ez("piyano", 36, VADI_A, .44, up=12, pan=.05, space=.36).ez("cello", 36, "D4/4 | E4/4 | B3/4 | F#4/4 | D4/4 | B3/4 | B3/4 | F#3/4", .36, "es", pan=.15, space=.42)
    p.arp("piyano", 44, "G Em7 Bm7 Bm7", "0 1 2 3 2 1 - -", .5, lo=47, hi=69, vel=.3, pan=-.12, space=.36).yay(["cello", "viyola"], 44, "G Em7 Bm7 Bm", lo=48, hi=66, n=3, vel=.32, swell=-.08)
    p.ez("klarnet", 44, "A4/1.5 B4/.5 F#4/2 | E4/4 | -/4 | B3/4", .42, pan=.1, space=.42)
    p.slow = [(176, 192, .7)]
    return p.play(-19.5, 8)
@piece
def ortak_kis():
    p = Parca(58, 3, room=5.2, seed=54)
    c1, c2 = "D D G G Bm7 Bm7 A7sus A7sus D/F# D/F# G G Em9 Em9 A7sus A7sus", "G G D/F# D/F# Em9 Em9 Bm7 Bm7 G A7sus D D"
    t1 = "A5/2 B5/1 | F#5/3 | E5/3 | -/3 | A5/2 B5/1 | D6/3 | B5/2 A5/1 | E5/3 | A5/2 F#5/1 | D5/3 | E5/2 D5/1 | B4/3 | D5/2 E5/1 | F#5/3 | E5/3 | A4/3"
    t2 = "D5/2 B4/1 | G5/3 | F#5/2 E5/1 | A4/3 | B4/2 D5/1 | G5/2 F#5/1 | F#5/3 | D5/3 | A5/2 B5/1 | F#5/2 E5/1 | D5/3 | A4/3"
    p.ez("piyano", 0, "D3+A3/3 | F#4/3 | D3+A3/3 | E4/3", .36, "arp", pan=-.1, space=.42)
    for bar, c in ((4, c1), (20, c2), (32, c1)):
        p.arp("piyano", bar, c, "0 1 2 - - -" if bar != 32 else "0 1 2 3 2 1", .5, lo=45, hi=66, n=4, vel=.33, pan=-.12, space=.4)
        if bar >= 20: p.yay(["viyola", "keman"], bar, c, lo=57, hi=78, n=3, vel=.28, space=.5, db=-2).bas("cello", bar, c, lo=38, vel=.3)
    p.ez("piyano", 4, t1, .42, pan=.08, space=.42).ez("cancubuk", 20, t2, .42, pan=.12, space=.5).ez("piyano", 32, t1, .42, pan=.08, space=.42).ez("flut", 32, t1, .4, "es", up=-12, third=2, pan=-.15, space=.45, db=-1)
    p.ez("metal", 8, "-/3 | -/2 A6/1 | -/3 | -/3 | -/3 | F#6/3 | -/3 | -/3 | -/3 | -/1 B6/2 | -/3 | E6/3", .28, "renk", pan=.4, space=.6, db=-3).ez("metal", 36, "A6/3 | -/3 | -/3 | F#6/3 | -/3 | -/3 | E6/3 | -/3 | -/3 | D6/3", .28, "renk", pan=.4, space=.6, db=-3)
    p.yay(["viyola", "keman"], 48, "G D/F# G D D", lo=57, hi=76, n=3, vel=.26, space=.5, db=-2, swell=-.06).ez("piyano", 48, "A5/2 B5/1 | F#5/3 | E5/3 | D3+A3+D5/3 | A5/3", .36, pan=.05, space=.48)
    p.slow = [(144, 159, .7)]
    return p.play(-20, 9)
@piece
def ortak_gece():
    p = Parca(66, 3, room=4.2, dark=1.25, seed=55)
    bes = "0 2 1"
    p.arp("piyano", 0, "D G D A7sus", bes, 1, lo=43, hi=64, n=3, vel=.34, pan=-.1, space=.32)
    c2 = "G A Bm7 Bm7 Em7 A7sus D D G A F#m7 Bm7 Em7 G A7sus A7sus"
    t2 = "B4/2 D5/1 | C#5/2 A4/1 | B4/1 A4/1 F#4/1 | F#4/3 | G4/2 B4/1 | A4/1 G4/1 E4/1 | F#4/3 | -/3 | B4/2 D5/1 | E5/2 C#5/1 | A4/2 C#5/1 | B4/3 | G4/1 A4/1 B4/1 | D5/2 B4/1 | A4/3 | E4/3"
    for bar, c in ((4, NA), (20, c2), (36, NA)):
        p.arp("piyano", bar, c, bes, 1, lo=43, hi=64, n=3, vel=.32, pan=-.1, space=.32)
        p.yay(["cello", "viyola"], bar, c, lo=48, hi=65, n=2 if bar == 4 else 3, vel=.32, db=-1)
        if bar >= 20: p.bas("bas", bar, c, lo=33, vel=.32, db=-1)
    p.ez("kalinkaval", 4, GECE_A, .46, pan=.1, space=.42).ez("flut", 20, t2, .46, pan=.05, space=.42)
    p.ez("cello", 36, GECE_A, .46, pan=.05, space=.42).ez("arp", 36, GECE_A, .3, "es", up=12, pan=.3, space=.45, db=-2)
    p.arp("piyano", 52, "G D/F# G D D D", bes, 1, lo=43, hi=64, n=3, vel=.28, pan=-.1, space=.38).yay(["cello", "viyola"], 52, "G D/F# G D D D", lo=48, hi=65, n=3, vel=.3, swell=-.1)
    p.ez("kalinkaval", 52, "A4/2 B4/1 | F#4/3 | E4/3 | D4/3 | -/3 | A3/3", .4, pan=.1, space=.5)
    p.slow = [(156, 174, .7)]
    return p.play(-20, 8)

# ---------------------------------------------------------------- the workshop: hands that know what they do
@piece
def atolye():
    p = Parca(80, room=2.2, sway=.02, seed=61)
    c1, c2, c3 = "D Gmaj7 Bm7 A7sus", "Em7 G D/F# A7sus", "Bm7 F#m7 G D"
    k1, k2 = "0 - 2 1 - 3 - 2", "0 2 - 3 1 - 2 -"
    form = [(0, c1), (4, c1), (8, c2), (12, c1), (16, c3), (20, c3), (24, c2), (28, c1), (32, c1), (36, c3), (40, c2), (44, c1), (48, c1)]
    for i, (bar, c) in enumerate(form):
        p.arp("dilli", bar, c, k1 if i % 2 == 0 else k2, .5, lo=62, hi=81, vel=.36, pan=.18, space=.28, skip=.05, role="ezgi", db=-3)
        if i >= 1: p.bas("cellopiz", bar, c, "1/2.5 5/1.5", lo=38, vel=.4, space=.18)
        if i >= 2 and i != 7: p.vur("takoz", bar, "..o...o." if i % 2 else "..o..o..", times=4, vel=.26, pan=-.35, space=.22, db=-8).vur("boguktef", bar, "o.......", times=4, vel=.32, space=.22, db=-3)
        if i >= 4: p.yay(["cello", "viyola"], bar, c, lo=50, hi=67, n=3, vel=.32, db=-2)
    p.ez("piyano", 8, "-/2 B4/1 D5/1 | B4/4 | -/2 A4/1 F#4/1 | E4/4 | -/2 A4/1.5 B4/.5 | F#4/4 | -/2 D4/1 F#4/1 | E4/4 | F#4/1 B4/3 | A4/4 | B4/1 D5/3 | A4/4 | F#4/1 B4/3 | C#5/4 | B4/2 D5/2 | A4/4", .42, "es", pan=-.1, space=.34, db=2)
    p.ez("klarnet", 24, "G4/3 A4/1 | B4/4 | A4/2 F#4/2 | E4/4", .4, "es", pan=.05, space=.38, db=1)
    p.ez("piyano", 28, "A4/1.5 B4/.5 F#4/2 | -/4 | D4/1 E4/1 F#4/2 | E4/4", .42, "es", pan=-.1, space=.36, db=2)
    p.ez("klarnet", 36, "F#4/3 D4/1 | C#4/4 | D4/2 B3/2 | A3/4 | G4/3 A4/1 | B4/4 | A4/1.5 B4/.5 F#4/2 | E4/4", .42, "es", pan=.05, space=.38, db=1)
    p.ez("piyano", 44, "A4/1.5 B4/.5 F#4/2 | -/4 | A5/1.5 B5/.5 F#5/2 | E5/4 | A4/4 | B4/4 | F#4/4 | E4/4", .38, "es", pan=-.1, space=.4, db=2)
    p.ez("dilli", 52, "D4+A4/4", .3, pan=.18, space=.4, db=-3)
    p.slow = [(196, 212, .72)]
    return p.play(-21, 6)
@piece
def atolye_2():
    p = Parca(72, room=2.4, sway=.02, seed=62)
    c1, c2 = "G D/F# Em7 D G D/F# A7sus A7sus", "Bm7 G D A7sus Bm7 G Em7 A7sus"
    for i, (bar, c) in enumerate(((0, "G D/F# Em7 D"), (4, c1), (12, c2), (20, c1), (28, c2), (36, c1))):
        p.arp("marimba", bar, c, "0 1 2 1 0 2 1 2" if i % 2 else "0 2 1 2 0 1 2 1", .5, lo=55, hi=72, n=3, vel=.34, pan=.2, space=.26, skip=.06, role="ezgi", db=-4)
        if i: p.bas("kontra", bar, c, "1/3 5/1", lo=33, vel=.38, space=.18).arp("arp", bar, c, "- - - - - - 4 5", .5, lo=57, hi=76, vel=.3, pan=-.3, space=.4)
        if i >= 2: p.yay(["viyola", "keman"], bar, c, lo=54, hi=72, n=3, vel=.28, db=-2).vur("hisir", bar, "..o...o.", times=8, vel=.26, pan=-.3, space=.2, db=-11)
    p.ez("arp", 4, "D5/2 B4/2 | A4/4 | G4/2 B4/2 | F#4/4 | D5/2 E5/2 | F#5/2 D5/2 | E5/4 | -/4", .4, "es", pan=-.15, space=.36, db=2)
    p.ez("yumusak", 12, "F#4/2 A4/2 | B4/4 | A4/1.5 B4/.5 F#4/2 | E4/4 | F#4/2 A4/2 | D5/4 | B4/2 G4/2 | A4/4", .4, "es", pan=.05, space=.4, db=2)
    p.ez("arp", 20, "D5/2 B4/2 | A4/4 | G4/2 B4/2 | F#4/4 | D5/2 E5/2 | F#5/2 D5/2 | E5/4 | -/4", .4, "es", pan=-.15, space=.36, db=2)
    p.ez("kaval", 28, "D5/2 C#5/2 | B4/4 | A4/1.5 B4/.5 F#4/2 | E4/4 | D5/2 C#5/2 | B4/2 D5/2 | G4/4 | A4/4", .4, "es", pan=.05, space=.42, db=1)
    p.ez("yumusak", 36, "A4/4 | B4/4 | F#4/4 | E4/4 | A4/1.5 B4/.5 F#4/2 | -/4 | E4/4 | -/4", .36, "es", pan=.05, space=.45, db=2)
    p.arp("marimba", 44, "G D", "0 1 2 1 0 2 1 2", .5, lo=55, hi=72, n=3, vel=.28, pan=.2, space=.32, role="ezgi", db=-5).ez("arp", 46, "D3+A3+F#4/4", .34, pan=-.1, space=.42)
    p.slow = [(172, 188, .7)]
    return p.play(-21, 6)

# ---------------------------------------------------------------- four feasts
@piece
def senlik_akar():
    """The ice breaks: a round dance on the quay."""
    p = Parca(258, 6, room=2.6, sway=.02, seed=71)
    a = "D5/2 E5/1 F#5/2 A5/1 | B5/2 A5/1 F#5/3 | E5/2 F#5/1 E5/2 D5/1 | B4/3 A4/3 | D5/2 E5/1 F#5/2 A5/1 | B5/2 A5/1 F#5/2 E5/1 | D5/2 B4/1 C#5/2 E5/1 | D5/6"
    b = "A5/3 B5/2 F#5/1 | E5/3 D5/3 | G5/2 F#5/1 E5/2 D5/1 | E5/6 | A5/3 B5/2 F#5/1 | E5/2 F#5/1 G5/3 | F#5/2 E5/1 C#5/2 E5/1 | D5/6"
    ca, cb = "D G A7sus G D D/F# A7sus D", "D/F# Em7 G A7sus D/F# Em7 A7sus D"
    su = "0 1 2 3 2 1"
    p.arp("arp", 0, "D G D A7sus", su, 1, lo=54, hi=76, vel=.4, pan=-.2, space=.3).vur("cingirak", 2, "o..o..", 1, times=2, vel=.34, pan=.3, db=-8)
    for i, (bar, t, c) in enumerate(((4, a, ca), (12, a, ca), (20, b, cb), (28, a, ca), (40, b, cb), (48, a, ca), (56, a, ca), (64, b, cb), (72, a, ca))):
        p.arp("arp", bar, c, su, 1, lo=54, hi=76, vel=.38, pan=-.2, space=.3).bas("kontra", bar, c, "1/3 5/3", lo=33, vel=.46, space=.16)
        p.vur("tef", bar, "x..o.o", 1, times=8, vel=.4, space=.25, db=-1).vur("cingirak", bar, "o..o..", 1, times=8, vel=.32, pan=.3, space=.3, db=-9)
        if i: p.yay(["cello", "viyola"], bar, c, lo=48, hi=66, n=3, vel=.36, db=-2)
        p.ez(["kaval", "flut", "incekaval", "kaval", "flut", "incekaval", "yumusak", "keman", "flut"][i], bar, t, .54, pan=.08, space=.32)
        if i in (1, 3, 5, 8): p.ez("cancubuk", bar, t, .36, "es", pan=.3, space=.4)
        if i in (4, 7, 8): p.ez("kaval", bar, t, .44, "es", third=-2, pan=-.15, space=.34)
    p.arp("arp", 36, "G D Em7 A7sus", su, 1, lo=54, hi=76, vel=.36, pan=-.2, space=.35).yay(["cam"], 36, "G A7sus", each=2, lo=66, hi=81, n=2, vel=.36, space=.5).ez("kalinkaval", 36, "A4/2 B4/1 F#4/3 | E4/6 | A4/2 B4/1 D5/3 | E5/6", .46, pan=.05, space=.42)
    p.arp("arp", 80, "G D G D", su, 1, lo=54, hi=76, vel=.32, pan=-.2, space=.35).ez("flut", 80, "A5/2 B5/1 F#5/3 | E5/6 | D5/6 | D5/6", .42, space=.42)
    p.slow = [(480, 504, .68)]
    return p.play(-18, 5)
@piece
def senlik_esin():
    """Kite day: everybody looks up."""
    p = Parca(112, room=3, sway=.025, seed=72)
    a = "A4/.5 B4/.5 E5/1 F#5/1 E5/1 | D5/.5 E5/.5 F#5/1 A5/2 | B5/1 A5/.5 F#5/.5 E5/1 D5/1 | E5/4 | A4/.5 B4/.5 E5/1 F#5/1 E5/1 | D5/.5 E5/.5 F#5/1 B5/2 | A5/1 F#5/.5 E5/.5 D5/1 B4/1 | A4/4"
    b = "F#5/1.5 E5/.5 D5/1 A5/1 | B5/3 A5/1 | G5/1 F#5/.5 G5/.5 A5/1 F#5/1 | E5/4 | A5/1.5 B5/.5 F#5/2 | E5/1 F#5/1 D5/2 | B4/1 D5/1 E5/1 F#5/1 | E5/4"
    ca, cb = "A7sus D G A7sus A7sus D/F# G A", "D G Em7 A7sus D/F# Bm7 G A7sus"
    p.arp("cimbiz", 0, "A5 G D A7sus", "0 2 1 3 2 1 3 2", .5, lo=70, hi=88, vel=.38, pan=-.25, space=.34).vur("caki", 0, "o" + "." * 31, times=1, vel=.35, space=.5, db=-4)
    for i, (bar, t, c) in enumerate(((4, a, ca), (12, a, ca), (20, b, cb), (28, a, ca), (40, b, cb), (48, a, ca))):
        p.arp("cimbiz", bar, c, "0 2 1 3 2 1 3 2", .5, lo=70, hi=88, vel=.36, pan=-.25, space=.34, db=-1).bas("kontra", bar, c, "1/1.5 5/.5 8/1 5/1", lo=33, vel=.46, space=.16)
        p.vur("kucuktef", bar, "x.o.x.oo", times=8, vel=.4, pan=.1, space=.25, db=-2)
        if i: p.vur("alkis", bar, "..x...x.", times=8, vel=.36, pan=.25, space=.32, db=-6).yay(["viyola", "keman"], bar, c, lo=55, hi=74, n=3, vel=.34, db=-1)
        p.ez(["okarina", "incekaval", "flut", "incekaval", "flut", "incekaval"][i], bar, t, .54, pan=.06, space=.34)
        if i in (1, 3, 5): p.ez("okarina", bar, t, .42, "es", third=2 if i > 1 else -2, pan=.28, space=.38)
        if i in (2, 4): p.ez("cancubuk", bar, t, .34, "es", pan=.3, space=.42)
    p.yay(["org", "keman"], 36, "D/A G Em7 A7sus", lo=57, hi=76, n=3, vel=.34, space=.45).ez("okarina", 36, "A4/1.5 B4/.5 F#5/2 | E5/4 | A5/1.5 B5/.5 F#5/2 | E5/4", .46, pan=.2, space=.5).vur("kucuktef", 38, "o.o.o.oo", times=2, vel=.34, space=.3, db=-3)
    p.yay(["viyola", "keman"], 56, "D/A A5 A5", lo=55, hi=74, n=3, vel=.32).ez("okarina", 56, "A4/1.5 B4/.5 F#5/2 | E5/4 | A5/4", .44, pan=.1, space=.48).vur("caki", 57, "o.......", vel=.32, space=.55, db=-5)
    p.slow = [(220, 236, .7)]
    return p.play(-18, 6)
@piece
def senlik_kaya():
    """The harvest drum: the floor shakes, the soup is ready."""
    p = Parca(98, room=2.4, sway=.015, seed=73)
    a = "D4/1 D4/.5 E4/.5 F#4/1 A4/1 | B4/1 A4/.5 F#4/.5 A4/2 | G4/1 F#4/.5 E4/.5 D4/1 E4/1 | F#4/1 E4/3 | D4/1 D4/.5 E4/.5 F#4/1 A4/1 | B4/1 D5/.5 B4/.5 A4/2 | A4/1 B4/.5 F#4/.5 E4/1 C#4/1 | D4/4"
    b = "A4/2 B4/1 F#4/1 | E4/4 | G4/1 A4/.5 G4/.5 F#4/1 D4/1 | E4/4 | A4/2 B4/1 F#4/1 | E4/2 D4/1 B3/1 | D4/1 E4/1 F#4/1 E4/1 | D4/4"
    ca, cb = "D G Em7 A7sus D G A7sus D", "D/F# A7sus G A7sus D/F# Bm7 A7sus D"
    ana, yan = "X..x..x. X..x.xo.", "..x...x. ..x.x.x."
    p.vur("gurdavul", 0, ana, .5, times=2, vel=.5, space=.3).vur("kutuk", 2, yan, .5, times=1, vel=.4, pan=.3, space=.26)
    for i, (bar, t, c) in enumerate(((4, a, ca), (12, a, ca), (20, b, cb), (32, a, ca), (40, b, cb), (48, a, ca))):
        p.vur("gurdavul", bar, ana, .5, times=4, vel=.5, space=.3, db=1).vur("kutuk", bar, yan, .5, times=4, vel=.4, pan=.3, space=.26, db=-3)
        p.arp("marimba", bar, c, "0 2 1 2 0 2 1 2", .5, lo=50, hi=67, n=3, vel=.42, pan=.2, space=.22).bas("kontra", bar, c, "1/1.5 1/.5 5/2", lo=33, vel=.5, space=.15)
        if i: p.vur("alkis", bar, "..x...x.", .5, times=8, vel=.42, pan=-.25, space=.28, db=-5).yay(["cello", "viyola"], bar, c, lo=48, hi=66, n=3, vel=.4, db=-1)
        p.ez(["klarnet", "klarnet", "fagot", "kaval", "boru", "klarnet"][i], bar, t, .56, up=[0, 0, -12, 12, -12, 0][i], pan=-.08, space=.28)
        if i in (1, 5): p.ez("fagot", bar, t, .46, "es", up=-12, third=2, pan=.15, space=.28)
        if i in (3, 5): p.ez("balafon", bar, t, .42, "es", up=12, pan=-.28, space=.28)
        if i == 4: p.ez("klarnet", bar, t, .46, "es", third=2, pan=-.18, space=.3)
    p.vur("gurdavul", 28, "X..x..x. X..x.xo. X..xx.x. X.xxx.xx", .5, times=1, vel=.56, space=.3, db=1).vur("kutuk", 28, "..xx..xx .xx.x.xx", .5, times=2, vel=.42, pan=.3, space=.26, db=-2).vur("alkis", 28, "..x...x.", .5, times=4, vel=.42, pan=-.25, db=-5)
    p.arp("marimba", 56, "G D", "0 2 1 2 0 2 1 2", .5, lo=50, hi=67, n=3, vel=.38, pan=.2, space=.25).ez("klarnet", 56, "A4/1.5 B4/.5 F#4/2 | E4/4 | D4/4", .46, pan=-.05, space=.36).ez("kontra", 58, "D2/4", .5, "bas").vur("gurdavul", 58, "X", vel=.55, space=.4)
    p.slow = [(224, 236, .72)]
    return p.play(-18, 5)
@piece
def senlik_kor():
    """The night of embers: seven steps around the fire, two, two and three."""
    p = Parca(208, 7, room=2.8, sway=.02, seed=74)
    a = "B3/2 D4/2 F#4/3 | A4/2 B4/2 F#4/3 | E4/2 F#4/1 E4/1 D4/2 C#4/1 | D4/2 B3/5 | B3/2 D4/2 F#4/3 | B4/2 C#5/2 D5/3 | C#5/2 B4/1 A4/1 F#4/2 E4/1 | F#4/7"
    z = "B3/2 D4/2 F#4/3 | A4/2 B4/2 F#4/3 | E4/2 F#4/1 E4/1 D4/2 C#4/1 | D4/2 B3/5 | G4/2 A4/2 B4/3 | A4/2 F#4/2 E4/3 | D4/2 E4/1 D4/1 C#4/2 A3/1 | B3/7"
    b = "D5/2 C#5/2 B4/3 | A4/2 B4/2 F#4/3 | G4/2 A4/1 G4/1 F#4/3 | E4/7 | D5/2 C#5/2 B4/3 | A4/2 B4/2 D5/3 | C#5/2 B4/1 A4/1 C#5/3 | B4/7"
    ca, cz, cb = "Bm D/F# A7sus Bm Bm G A F#m7", "Bm D/F# A7sus Bm G D/A A7sus Bm", "G D/F# Em7 A7sus G D/F# F#m7 Bm"
    aksak = "x.o.x.o"
    p.vur("darbuka", 0, aksak, 1, times=4, vel=.42, space=.24).ez("ince", 2, "B3/2 F#4/2 B4/3 | A4/2 F#4/2 B3/3", .4, "es", pan=.2)
    for i, (bar, t, c) in enumerate(((4, a, ca), (12, z, cz), (20, b, cb), (28, z, cz), (40, a, ca), (48, b, cb), (56, z, cz))):
        p.vur("darbuka", bar, aksak, 1, times=8, vel=.42, pan=.1, space=.24).vur("davul", bar, "x...x..", 1, times=8, vel=.44, space=.28, db=-1)
        p.arp("ince", bar, c, "0 2 1 2 0 1 2", 1, lo=54, hi=71, n=3, vel=.36, pan=.28, space=.24).bas("cellopiz", bar, c, "1/4 5/3", lo=38, vel=.46, space=.18)
        if i: p.yay(["cello", "viyola"], bar, c, lo=48, hi=66, n=3, vel=.38, db=-1)
        if i >= 2: p.vur("cingirak", bar, "o...o..", 1, times=8, vel=.3, pan=-.3, space=.3, db=-10)
        p.ez("tel" if i != 5 else "keman", bar, t, .56, pan=-.1, space=.28)
        if i in (3, 4, 6): p.ez("klarnet", bar, t, .44, "es", pan=.15, space=.32)
        if i in (2, 5): p.ez("kaval", bar, t, .42, "es", third=-2, pan=.18, space=.34)
    p.vur("darbuka", 36, "X.o.x.oxoo.x.o", 1, times=2, vel=.46, space=.24).vur("davul", 36, "x...x..", 1, times=4, vel=.46, space=.28).ez("titrek", 36, "~A3/4 B3/3 | F#3/7 | ~A3/4 B3/3 | E3/7", .46, pan=-.1, space=.36)
    p.ez("tel", 64, "~A4/2 B4/2 F#4/3 | E4/7 | B3/7 | B2+F#3+B3/7", .46, pan=-.1, space=.4).yay(["cello", "viyola"], 64, "D/F# A7sus Bm Bm", lo=48, hi=66, n=3, vel=.34, swell=-.06).vur("davul", 64, "x......", 1, times=4, vel=.4, space=.34)
    p.slow = [(448, 476, .66)]
    return p.play(-18, 6)

# ---------------------------------------------------------------- a source wakes: the land takes a deep breath
def uyanis(lead, tune, colour, chords, seed, drum):
    p = Parca(58, room=6, seed=seed)
    p.yay(["bas", "cello"], 0, chords[0], each=2, lo=35, hi=57, n=2, vel=.3, db=2)
    p.vur(drum, 0, "o...o.......o...", vel=.34, space=.45)
    p.ez(lead, 0, tune, .55, pan=0, space=.42)
    p.vur("kabaran", 1.55, "x", vel=.5, space=.5, db=-1).vur("gurdavul", 3, "X.......o.......", vel=.55, space=.45, db=2)
    p.yay(["cello", "viyola", "keman"], 2, chords[1], lo=48, hi=76, n=4, vel=.42, swell=.1, db=4).bas("bas", 3, "D G D", lo=33, vel=.45, db=2)
    p.arp(colour, 3, "Dadd9 G69", "0 1 2 3 4 5 6 7", .25, lo=57, hi=76, vel=.4, pan=.2, space=.5, ring=5).ez("arp", 3, "D3+A3+F#4+A4+D5/4 | G2+D4+B4+E5/4 | D3+A3+E4+F#4+A4/4", .42, "es", pan=-.15, space=.45)
    p.ez("boru", 3, "A3/1.5 B3/.5 F#3/2 | E3/4 | D3/4", .42, "es", space=.55).vur("caki", 3, "o", vel=.36, space=.55, db=-3)
    p.slow = [(16, 24, .75)]
    return p.play(-17.5, 9)
@piece
def uyanis_kor(): return uyanis("tel", "~A3/1.5 B3/.5 F#3/2 | ~A4/1 B4/.5 C#5/.5 D5/1 E5/1 | F#5/4 | ~A4/1.5 B4/.5 F#4/2 | E4/4 | D4/4", "ince", ("Bm", "Em7 Dadd9 G69 Dadd9"), 81, "boguktef")
@piece
def uyanis_akar(): return uyanis("cancubuk", "A4/1.5 B4/.5 F#4/2 | A4/1 B4/.5 D5/.5 E5/1 F#5/1 | A5/4 | A4/1.5 B4/.5 F#5/2 | E5/4 | D5/4", "yumusak", ("G", "Em9 Dadd9 G69 Dadd9"), 82, "deniz")
@piece
def uyanis_kaya(): return uyanis("marimba", "A3/1.5 B3/.5 F#3/2 | A3/.5 B3/.5 D4/.5 E4/.5 F#4/1 A4/1 | D5/4 | A4/1.5 B4/.5 F#4/2 | E4/4 | D4/4", "balafon", ("D", "G Dadd9 G69 Dadd9"), 83, "davul")
@piece
def uyanis_esin(): return uyanis("okarina", "A4/1.5 B4/.5 F#5/2 | E5/1 F#5/.5 G5/.5 A5/2 | B5/4 | A5/1.5 B5/.5 F#5/2 | E5/4 | D5/4", "metal", ("A5", "A7sus Dadd9 G69 Dadd9"), 84, "kucuktef")

# ---------------------------------------------------------------- the lands by day once their source is awake: more hands, more light, and the word of the valley in the middle of their own tunes
VADI_3 = "A4/1 B4/1 F#4/1 | E4/3 | A4/1 B4/1 D5/1 | B4/1 A4/2 | A4/1 B4/1 F#4/1 | E4/2 D4/1 | F#4/1 E4/1 B3/1 | D4/3"
VADI_6 = "A4/2 B4/1 F#4/3 | E4/6 | A4/2 B4/1 D5/3 | B4/2 A4/4 | A4/2 B4/1 F#4/3 | E4/3 D4/2 E4/1 | F#4/2 E4/1 B3/3 | D4/6"
@piece
def kor_uyanik():
    p = Parca(68, room=3.6, seed=15); ilik = "0 1 2 3 4 3 2 1"                # the warm brooks
    p.arp("arp", 0, "Bm7 G", ilik, .5, lo=50, hi=74, vel=.36, pan=-.25, space=.38).ez("titrek", 1, "-/2 ~A4/1.5 B4/.5", .42, "es", pan=.2, space=.45)
    form = ((2, KA), (10, KB), (18, VM), (26, KA))
    for bar, c in form:
        p.arp("arp", bar, c, ilik, .5, lo=50, hi=74, vel=.34, pan=-.25, space=.38).yay(["cello", "viyola", "keman"], bar, c, lo=47, hi=72, n=4, vel=.42, db=1).bas("kontra", bar, c, "1/2.5 5/1.5", lo=35, vel=.42)
        p.vur("boguktef", bar, "o..o.... o....o..", times=4, vel=.42, space=.3)
        if bar != 18: p.vur("davul", bar, "x....... o.......", times=4, vel=.36, space=.35, db=-2)
    p.ez("tel", 2, KOR_A, .54, pan=-.1, space=.3).ez("kaval", 2, KOR_A.replace("~", ""), .42, "es", third=-2, pan=.2, space=.4)
    p.ez("klarnet", 10, KOR_B.replace("~", ""), .5, pan=.05, space=.35).ez("keman", 10, KOR_B.replace("~", ""), .42, "es", pan=.15, space=.42).ez("tel", 10, "B3+F#4/4 | A3+E4/4 | G3+E4/4 | F#3+B3/4 | G3+D4/4 | A3+C#4/4 | A3+E4/4 | B3+F#4/4", .4, "renk", pan=-.25)
    p.ez("flut", 18, VADI_A, .5, pan=.05, space=.4).ez("tel", 18, "~A4/1.5 B4/.5 F#4/2 | E4/4 | -/4 | -/2 D4/1 F#4/1 | ~A4/1.5 B4/.5 F#4/2 | E4/4 | -/4 | B3+F#4/4", .46, "es", pan=-.2, space=.32)
    p.ez("boru", 18, "F#3/4 | G3/4 | B3/4 | A3/4 | F#3/4 | G3/4 | B3/4 | B3/4", .42, "renk", space=.5)
    p.ez("tel", 26, KOR_A, .56, pan=-.12, space=.3).ez("keman", 26, KOR_A.replace("~", ""), .46, "es", pan=.1, space=.4).ez("cello", 26, KOR_A.replace("~", ""), .42, "es", up=-12, pan=.2, space=.4)
    p.yay(["cello", "viyola"], 34, "G Em9 Gmaj7 Bm7 Bm7", lo=45, hi=67, n=4, vel=.38, swell=-.1).arp("arp", 34, "G Em9 Gmaj7 Bm7", ilik, .5, lo=50, hi=74, vel=.3, pan=-.25, space=.42)
    p.ez("titrek", 34, "~A4/1.5 B4/.5 F#4/2 | E4/4 | ~A3/1.5 B3/.5 F#3/2 | D4/4 | B2+F#3+B3/4", .46, pan=-.05, space=.45)
    p.slow = [(144, 156, .72)]
    return p.play()
@piece
def akar_uyanik():
    p = Parca(82, 3, room=4.8, seed=25); dalga, geri = "0 1 2 3 4 3", "4 3 2 1 2 3"
    p.arp("arp", 0, "Gmaj7 Gmaj7 A/G A/G", dalga, .5, lo=50, hi=74, vel=.34, pan=-.25, space=.4).ez("cancubuk", 2, "A5/1 B5/1 F#5/1 | E5/3", .4, "es", pan=.25, space=.55)
    form = ((4, AA), (12, AB), (20, VA), (28, AA), (36, VB), (44, AA))
    for bar, c in form:
        p.arp("arp", bar, c, dalga, .5, lo=50, hi=74, vel=.36, pan=-.25, space=.4).yay(["cello", "viyola", "cam"], bar, c, lo=45, hi=76, n=4, vel=.38, space=.48).bas("bas", bar, c, lo=31, vel=.36)
        if bar >= 20: p.arp("buyukarp", bar, c, geri, .5, lo=62, hi=86, vel=.28, pan=.3, space=.5, db=-3)
    p.ez("kaval", 4, AKAR_A, .52, pan=.05, space=.42).ez("kalinkaval", 4, AKAR_A, .42, "es", up=-12, pan=-.15, space=.45)
    p.ez("flut", 12, AKAR_B, .5, pan=.1, space=.42).ez("kaval", 12, AKAR_B, .42, "es", third=-2, pan=-.15, space=.42)
    p.ez("cancubuk", 20, VADI_3, .46, up=12, pan=.15, space=.5).ez("cello", 20, VADI_3, .5, pan=-.05, space=.4).ez("boru", 20, "D4/3 | D4/3 | F#4/3 | E4/3 | D4/3 | D4/3 | B3/3 | A3/3", .38, "renk", space=.55)
    p.ez("kaval", 28, AKAR_A, .52, pan=.05, space=.42).ez("flut", 28, AKAR_A, .4, "es", third=2, pan=.2, space=.45)
    p.ez("kaval", 36, VADI_3.replace("A4/1 B4/1 F#4/1 | E4/3 |", "D5/2 B4/1 | A4/3 |", 1), .5, pan=.05, space=.42).ez("cancubuk", 36, "D5/3 | A5/3 | B4/3 | F#5/3 | D5/3 | A5/3 | E5/3 | D5/3", .36, "renk", pan=.3, space=.55)
    p.ez("keman", 44, AKAR_A, .48, pan=.08, space=.45).ez("kaval", 44, AKAR_A, .44, "es", pan=-.1, space=.42).ez("kalinkaval", 44, AKAR_A, .4, "es", up=-12, third=2, pan=-.25, space=.45)
    p.yay(["cello", "viyola", "cam"], 52, "D/F# Em9 Gmaj7 Gmaj7 Gmaj7", lo=45, hi=76, n=4, vel=.34, space=.52, swell=-.1).arp("arp", 52, "D/F# Em9 Gmaj7", dalga, .5, lo=50, hi=74, vel=.3, pan=-.25, space=.45)
    p.ez("cancubuk", 52, "A4/1 B4/1 F#5/1 | E5/3 | A5/1 B5/1 F#5/1 | E5/3 | D5/3", .4, pan=.1, space=.55)
    p.vur("deniz", 0, "o" + "." * 47, times=3, vel=.4, space=.4, db=-6); p.slow = [(156, 171, .72)]
    return p.play(-19.5, 9)
@piece
def kaya_uyanik():
    p = Parca(188, 6, room=2.8, sway=.025, seed=35); zemin = "0 - 2 1 - 2"
    p.vur("davul", 0, "x..o.o x..o.o", 1, times=2, vel=.42, space=.25).arp("marimba", 0, "D G D G", zemin, 1, lo=50, hi=66, n=3, vel=.4, pan=.22, space=.22).ez("boru", 1, "A3/2 B3/1 F#3/3 | E3/6", .4, "es", space=.5)
    form = ((4, YA), (12, YZ), (20, VA), (28, YB), (36, YZ), (44, VA), (52, YZ))
    for bar, c in form:
        p.arp("marimba", bar, c, zemin, 1, lo=50, hi=67, n=3, vel=.4, pan=.22, space=.22).bas("kontra", bar, c, "1/3 5/3", lo=33, vel=.46, space=.15).yay(["cello", "viyola", "keman"], bar, c, lo=47, hi=70, n=4, vel=.38, db=-1)
        p.vur("davul", bar, "x..o.. x..o.o", 1, times=4, vel=.42, space=.25).vur("hisir", bar, "o.oo.o", 1, times=8, vel=.4, pan=-.35, space=.2, db=-9)
        if bar in (20, 44): p.arp("arp", bar, c, "0 1 2 3 4 3", 1, lo=54, hi=78, vel=.32, pan=-.3, space=.35)
    p.ez("klarnet", 4, KAYA_A, .52, pan=-.1, space=.28).ez("fagot", 4, KAYA_A, .42, "es", third=-5, pan=.15, space=.28)
    p.ez("kaval", 12, KAYA_Z, .5, up=12, pan=.1, space=.32).ez("klarnet", 12, KAYA_Z, .46, "es", pan=-.12, space=.28)
    p.ez("cello", 20, VADI_6, .52, pan=-.05, space=.32).ez("balafon", 20, VADI_6, .4, "es", pan=.25, space=.28).ez("flut", 20, "A5/6 | B5/6 | F#5/6 | E5/6 | A5/6 | E5/6 | D5/6 | D5/6", .36, "renk", pan=.1, space=.5)
    p.ez("boru", 28, KAYA_B, .48, up=-12, space=.38).ez("klarnet", 28, KAYA_B, .44, "es", third=2, pan=-.15, space=.3)
    p.ez("klarnet", 36, KAYA_Z, .52, pan=-.1, space=.28).ez("kaval", 36, KAYA_Z, .42, "es", up=12, pan=.15, space=.32).ez("fagot", 36, KAYA_Z, .4, "es", third=-5, pan=.2, space=.28)
    p.ez("keman", 44, VADI_6, .5, pan=.05, space=.38).ez("klarnet", 44, VADI_6, .44, "es", third=-2, pan=-.15, space=.3).ez("boru", 44, "D4/6 | D4/6 | F#4/6 | E4/6 | D4/6 | D4/6 | B3/6 | A3/6", .4, "renk", space=.5)
    p.ez("klarnet", 52, KAYA_Z, .54, pan=-.1, space=.28).ez("keman", 52, KAYA_Z, .42, "es", pan=.1, space=.38).ez("fagot", 52, KAYA_Z, .44, "es", third=-5, pan=.18, space=.28)
    p.arp("marimba", 60, "G D G D", zemin, 1, lo=50, hi=66, n=3, vel=.34, pan=.22, space=.25).yay(["cello", "viyola"], 60, "G D G D D", lo=45, hi=66, n=4, vel=.34, swell=-.1)
    p.ez("klarnet", 60, "A4/2 B4/1 F#4/3 | E4/6 | A3/2 B3/1 F#3/3 | D4/6 | D3+A3/6", .44, pan=-.05, space=.35); p.slow = [(372, 390, .7)]
    return p.play(-19, 6)
@piece
def esin_uyanik():
    p = Parca(72, room=4.6, sway=.055, seed=45); uc = "0 2 1 3 2 1 3 2"
    p.yay(["org", "keman"], 0, "A5 A7sus", lo=57, hi=76, n=3, vel=.32, space=.5).ez("okarina", 0, "A5/1.5 B5/.5 F#5/2 | E5/4", .42, pan=.3, space=.6, db=-3).ez("incekaval", 1, "-/2 A4/1 B4/1", .4, "es", pan=-.2, space=.5)
    form = ((2, EA), (10, EB), (18, VA), (26, EA), (34, EB))
    for bar, c in form:
        p.yay(["viyola", "keman", "org"], bar, c, lo=52, hi=78, n=4, vel=.38, space=.48).arp("cimbiz", bar, c, uc, .5, lo=69, hi=88, vel=.32, pan=-.3, space=.42, db=-1).bas("kontra", bar, c, "1/2.5 5/1.5", lo=33, vel=.4, space=.25)
        p.vur("kucuktef", bar, "o..o..o.", times=8, vel=.34, pan=.2, space=.32, db=-3).vur("cingirak", bar, "o...o...", times=8, vel=.3, pan=.3, space=.4, db=-10)
        if bar >= 18: p.arp("arp", bar, c, "0 1 2 3 4 3 2 1", .5, lo=52, hi=76, vel=.32, pan=.25, space=.42, db=-1)
    p.ez("incekaval", 2, ESIN_A, .5, pan=.05, space=.42).ez("flut", 2, ESIN_A, .42, "es", third=-2, pan=-.2, space=.42)
    p.ez("okarina", 10, ESIN_B, .5, pan=.1, space=.45).ez("cancubuk", 10, "E5/4 | C#5/4 | A5/4 | E5/4 | F#5/4 | E5/4 | D5/4 | E5/4", .32, "renk", pan=.35, space=.55)
    p.ez("flut", 18, VADI_A, .5, up=12, pan=0, space=.42).ez("keman", 18, VADI_A, .46, "es", pan=.12, space=.42).ez("boru", 18, "D4/4 | B3/4 | D4/4 | D4/4 | A3/4 | A3/4 | B3/4 | A3/4", .4, "renk", space=.52)
    p.ez("okarina", 24, "-/2 A5/1 B5/1 | F#5/2 E5/2", .36, "es", pan=.35, space=.6)
    p.ez("incekaval", 26, ESIN_A, .52, pan=.05, space=.42).ez("okarina", 26, ESIN_A, .4, "es", third=2, pan=.25, space=.48)
    p.ez("flut", 34, ESIN_B, .52, pan=0, space=.42).ez("incekaval", 34, ESIN_B, .44, "es", third=-2, pan=-.2, space=.42).ez("keman", 34, ESIN_B, .4, "es", up=-12, pan=.15, space=.45)
    p.yay(["org", "keman"], 42, "D/A G A7sus A5", lo=57, hi=76, n=3, vel=.32, space=.52, swell=-.1).ez("okarina", 42, "A5/1.5 B5/.5 F#5/2 | E5/4 | -/2 A4/.5 B4/.5 E5/1 | A5/4", .42, pan=.2, space=.58); p.slow = [(172, 184, .74)]
    return p.play(-19.5, 9)

# ---------------------------------------------------------------- the Night of the Four Breaths
@piece
def dort_nefes():
    p = Parca(60, room=5, seed=91)
    p.yay(["bas", "cello"], 0, "D D", each=4, lo=38, hi=57, n=2, vel=.3)
    p.ez("titrek", 0, "A3+A4/4", .5, pan=-.3, space=.45).ez("cancubuk", 1, "B4/4", .5, pan=.3, space=.5).ez("marimba", 2, "F#3+F#4/4", .5, pan=-.15, space=.42).ez("okarina", 3, "E5/4", .46, pan=.15, space=.55, db=-3)
    p.ez("titrek", 4, "~A4/4", .5, pan=-.3, space=.42).ez("cancubuk", 5, "B5/4", .46, pan=.3, space=.5).ez("marimba", 6, "F#4/4", .5, pan=-.15, space=.42).ez("incekaval", 7, "E5/4", .46, pan=.15, space=.5)
    p.vur("boguktef", 4, "o..o....", times=4, vel=.38, space=.35)
    # Each people speaks once, in its own voice, and leaves the word to the next.
    p.ez("tel", 8, "B3/1 D4/.5 E4/.5 F#4/2 | ~A4/1.5 B4/.5 F#4/1 E4/1 | D4/1 E4/.5 D4/.5 B3/2 | B3/4", .54, pan=-.25, space=.32).bas("cello", 8, "Bm D/F# G Bm", lo=35, vel=.4).vur("boguktef", 8, "x..o....", times=4, vel=.42, space=.3)
    p.ez("kalinkaval", 12, "B3/1.5 D4/.5 E4/2 | F#4/1.5 A4/.5 B4/2 | A4/1 B4/1 F#4/2 | E4/4", .5, pan=.2, space=.44).arp("arp", 12, "Gmaj7 Bm7 D/F# Em9", "0 1 2 3 4 3 2 1", .5, lo=50, hi=74, vel=.36, pan=-.2, space=.4).yay(["titresim", "cam"], 12, "Gmaj7 Bm7 D/F# Em9", lo=59, hi=79, n=2, vel=.36, space=.55)
    p.ez("klarnet", 16, "D4/1 E4/.5 F#4/.5 A4/2 | B4/1 A4/.5 F#4/.5 E4/2 | D4/1 E4/1 G4/1 E4/1 | F#4/4", .52, pan=-.1, space=.32).arp("marimba", 16, "D G Em7 D", "0 2 1 2", .5, lo=50, hi=67, n=3, vel=.4, pan=.2, space=.25).vur("gurdavul", 16, "x..o..x.", times=4, vel=.44, space=.35).bas("kontra", 16, "D G Em7 D", "1/2 5/2", lo=33, vel=.45)
    p.ez("okarina", 20, "A4/.5 B4/.5 E5/3 | F#5/1 E5/1 D5/2 | A5/1.5 B5/.5 F#5/2 | E5/4", .5, pan=.1, space=.45).yay(["org", "keman"], 20, "A7sus G D/A A7sus", lo=57, hi=76, n=3, vel=.36, space=.45).arp("cimbiz", 20, "A7sus G D/A A7sus", "0 2 1 3 2 1 3 2", .5, lo=70, hi=88, vel=.34, pan=-.28, space=.42)
    p.vur("kabaran", 22.4, "x", vel=.4, space=.5, db=-3)
    def hep(bar, tune, c, lead, second, k=1.0, drums=True):
        p.arp("arp", bar, c, "0 1 2 3 4 3 2 1", .5, lo=50, hi=74, vel=.38 * k, pan=-.25, space=.36).arp("marimba", bar, c, "0 - 2 1 - 2 1 -", .5, lo=50, hi=67, n=3, vel=.36 * k, pan=.25, space=.28, db=-2)
        p.yay(["cello", "viyola", "keman", "keman"], bar, c, lo=48, hi=76, n=4, vel=.44 * k, db=1).bas("bas", bar, c, lo=33, vel=.42 * k)
        for i, w in enumerate(lead): p.ez(w, bar, tune, .54 * k, "ezgi" if not i else "es", pan=[.05, -.2, .25][i], space=.38)
        for i, w in enumerate(second): p.ez(w, bar, tune, .44 * k, "es", third=-2, pan=[-.2, .22][i], space=.38)
        if drums: p.vur("gurdavul", bar, "x..o..o.", times=8, vel=.42 * k, space=.34).vur("boguktef", bar, "..o...oo", times=8, vel=.34, pan=.15, space=.28, db=-3)
    hep(24, VADI_A, VA, ["flut"], ["klarnet"], .9, False)
    hep(32, VADI_B, VB, ["cello"], ["kaval"], .95)
    p.ez("tel", 36, "~D5/1.5 E5/.5 B4/2 | A4/4", .42, "es", pan=-.3, space=.34)
    hep(40, VADI_A, VA, ["keman", "flut", "tel"], ["klarnet", "kaval"], 1.05)
    p.ez("boru", 40, "D4/4 | B3/4 | D4/4 | B3/4 | A3/4 | A3/4 | B3/4 | A3/4", .44, "renk", space=.5, db=3).vur("kabaran", 38.4, "x", vel=.45, space=.5, db=-2)
    hep(48, VADI_B, VB, ["keman", "incekaval"], ["klarnet"], 1.05)
    p.ez("boru", 52, "D4/1.5 E4/.5 B3/2 | A3/4", .44, "es", space=.48)
    # And then it is quiet again, and warm.
    p.yay(["cello", "viyola"], 56, "G D/F# G69 Dadd9 Dadd9 Dadd9", lo=45, hi=69, n=4, vel=.38, swell=-.12)
    p.arp("arp", 56, "G D/F# G69 Dadd9", "0 1 2 3 4 3 2 1", .5, lo=50, hi=74, vel=.32, pan=-.2, space=.42)
    p.ez("flut", 56, "A4/1.5 B4/.5 F#4/2 | E4/4 | -/4 | D4/4", .42, pan=.05, space=.45)
    p.ez("titrek", 60, "A3/1 -/3", .42, pan=-.3, space=.5).ez("cancubuk", 60, "-/1 B4/3", .4, "es", pan=.3, space=.5, db=3).ez("marimba", 60, "-/2 F#4/2", .42, "es", pan=-.15, space=.45, db=3).ez("okarina", 60, "-/3 E5/1 | D5/4", .4, "es", pan=.15, space=.55, db=1)
    p.ez("arp", 61, "D2+A2+D3+A3+F#4+A4+D5/4", .36, "es", pan=0, space=.5)
    p.slow = [(236, 248, .7)]
    return p.play(-18, 10)

# ---------------------------------------------------------------- the Round Floor: a real round. One tune of four lines over one ground; every voice sings all of it, each begins when the one before has come to the second line.
TUR = ["A4/1.5 B4/.5 F#4/2 | E4/2 A4/1 -/1", "F#5/1.5 E5/.5 D5/1 B4/1 | C#5/1 E5/1 F#5/2", "D5/.5 A4/.5 F#4/.5 A4/.5 B4/.5 F#4/.5 D4/.5 F#4/.5 | E4/.5 A4/.5 C#5/.5 E5/.5 D5/1 -/1", "D4/1 D4/.5 E4/.5 F#4/1 D4/1 | E4/1 E4/.5 C#4/.5 D4/1.5 -/.5"]
TB = "D Bm A7sus D"
SESLER = [("tel", 0, -.35, .3, 0), ("kaval", 0, .3, .4, -2), ("marimba", -12, -.12, .35, 1), ("cancubuk", 0, .15, .45, -3)]
def cember(n, seed, who):
    p = Parca(92, room=2.6, seed=seed, sway=.02); times = 3 if n < 4 else 2; last = 8 * times + 2 * (n - 1)
    for k, i in enumerate(who):
        name, up, pan, space, db = SESLER[i]
        for r in range(times): p.ez(name, 2 + 2 * k + 8 * r, " | ".join(TUR), .5 + .03 * r, up=up, pan=pan, space=space, db=db)
    p.vur("boguktef", 0, "x..o..o.", times=2 + last - 1, vel=.36, space=.3).vur("kucuktef", 6, "..o...oo", times=last - 6, vel=.3, pan=.25, space=.35, db=-3)
    p.bas("kontra", 2, TB * 1 + (" " + TB) * (last // 2 - 1), "1/1.5 5/.5", each=.5, lo=38, vel=.36)
    p.arp("ince", 2 + 2 * n, " ".join([TB] * ((last - 2 * n) // 2)), "0 2 1 2", .5, each=.5, lo=54, hi=71, n=3, vel=.28, pan=.35, db=-3)
    if n > 2: p.vur("alkis", 2 + 8 * (times - 1), "..x...x.", times=6, vel=.24, space=.5, db=-5)      # those on the steps join in
    p.yay(["cello", "viyola"], last + 1, "A7sus Dadd9", lo=45, hi=66, n=3, vel=.3).ez("cancubuk", last + 2, "D4+A4+F#5/4", .32, "renk", space=.5)
    p.slow = [(4 * last - 2, 4 * last + 12, .7)]
    return p
@piece
def cember_2(): return cember(2, 91, (0, 1)).play(-20, 6)
@piece
def cember_3(): return cember(3, 92, (2, 0, 1)).play(-20, 6)
@piece
def cember_4(): return cember(4, 93, (0, 3, 2, 1)).play(-20, 6)

if __name__ == "__main__":
    out = sys.argv[1]
    if out == "-":                              # only read: which tones rub, how long it takes
        for name in sys.argv[2:] or PIECES:
            Parca.play = lambda p, *_: (p.clash(), p.end, p.clock(p.end)[1][-1])
            c, e, t = PIECES[name](); print(f"{name:16s} {e:5.0f} beats {t:4.0f} s  {len(c)} rubs  " + "  ".join(f"bar {a}: {w} {m} {v} {k}" for a, w, m, v, k in c[:14]))
        sys.exit()
    os.makedirs(out, exist_ok=True)
    for name in sys.argv[2:] or PIECES:
        x = PIECES[name](); write(f"{out}/{name}.wav", x); print(f"{name:16s} {len(x) / 48000:6.1f} s  {loudness(x):6.1f} LUFS  peak {abs(x).max():.2f}", flush=True)
