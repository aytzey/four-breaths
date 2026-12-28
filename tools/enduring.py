#!/usr/bin/env python3
"""enduring.py [rounds] [seed] > build/uzun.json   A tape for a long life: the full town of docs/bant/dolu.json with 150 people and more, at the highest speed, while restless hands build, move, take down, save, load, start other valleys and open every page. Play it with LONG=600 tools/vega.sh; times.txt then tells memory and long frames, round by round."""
import json, os, random, sys
rounds, dice = int(sys.argv[1]) if len(sys.argv) > 1 else 6, random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 1)
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
data = lambda n: json.load(open(f"{R}/data/{n}.json"))
defs = [b["id"] for b in data("buildings") if b["kind"] not in ("anit", "yol")]
pages = ["insa:kor", "insa:akar=sus", "insa:kaya", "insa:esin", "insa:ortak", "insa:yol", "istekler", "ambar", "takas", "mektup", "zanaat", "zanaat:kum=3|erit2|fener", "zanaat:odun=2", "defter", "defter:bilesikler=2", "defter:ozellikler", "defter:kaliplar", "defter:eserler", "defter:mallar", "defter:teknikler", "mola", "ayarlar"]
t = [s for s in json.load(open(f"{R}/docs/bant/dolu.json")) if s["do"] in ("new", "place", "path")]       # its first step starts the calm game, and every valley after it stays calm
t += [{"do": "goods", "n": 300}, {"do": "bond", "n": 70}, {"do": "place", "def": "zanaat", "x": 70, "y": 75}]
for _ in range(9): t += [{"do": "run", "days": 5}, {"do": "goods", "n": 300}]
t += [{"do": "save", "name": "uzun", "wait": 1}, {"do": "gc", "wait": 1}, {"do": "speed", "speed": 4}]
item = {"do": "item", "blueprint": "fener", "color": "E0A040", "light": 6, "nth": 0, "quality": 80}
for r in range(rounds):
    t += [{"do": "measure", "name": f"round {r + 1}", "seconds": 24, "wait": 0}]
    for p in dice.sample(pages, len(pages)):
        t += [{"do": "page", "page": p, "wait": .35}, {"do": "page", "page": "", "wait": .1}]
        k = dice.randrange(9)
        if k < 3: t += [{"do": "place", "def": dice.choice(defs), "x": dice.randint(40, 95), "y": dice.randint(40, 100), "turn": dice.randrange(4), "now": k > 0, "try": True}]
        elif k == 3: t += [{"do": "remove", "nth": dice.randint(1, 200), "try": True}]
        elif k == 4: t += [{"do": "move", "nth": dice.randint(1, 200), "x": dice.randint(40, 95), "y": dice.randint(40, 100), "turn": dice.randrange(4), "try": True}]
        elif k == 5: t += [{"do": "path", "x": (x := dice.randint(45, 90)), "y": (y := dice.randint(45, 90)), "x2": x + 8, "kind": dice.randrange(4)}]
        elif k == 6: t += [{"do": "camera", "x": dice.randint(40, 90), "y": dice.randint(40, 90), "far": dice.choice([20, 45, 90, 190]), "pitch": dice.randint(20, 70), "yaw": dice.randint(0, 359)}]
        elif k == 7: t += [{"do": "pick", "nth": dice.randint(1, 150), "wait": .2}, {"do": "pick", "person": dice.randint(2, 200), "wait": .2}, {"do": "pick", "nth": 9999}]
        else: t += [item, {"do": "breath", "on": bool(dice.randrange(2))}, {"do": "photo", "on": True, "wait": .2}, {"do": "photo", "on": False}]
    t += [{"do": "run", "days": 1.1, "wait": .3}, {"do": "save", "name": "uzun"}, {"do": "gc", "wait": .5}]
    t += [{"do": "festival", "id": dice.choice(["buz_cozulumu", "ucurtma_gunu", "hasat_davulu", "kor_gecesi"])}, {"do": "hour", "hour": 20, "wait": 1}, {"do": "festival", "id": ""}, {"do": "season", "season": r % 4, "wait": .5}]
    t += [{"do": "new", "seed": r + 2, "wait": 1}, {"do": "gc", "wait": .5}, {"do": "load", "name": "uzun", "wait": 1}, {"do": "speed", "speed": 4}]
    t += [{"do": "wait", "wait": 1}]
t += [{"do": "page", "page": "", "wait": 1}, {"do": "camera", "x": 64, "y": 66, "far": 90, "pitch": 38, "yaw": 20, "wait": 2}, {"do": "shot", "name": "son"}, {"do": "gc", "wait": 1}, {"do": "measure", "name": "end", "seconds": 4}]
json.dump(t, sys.stdout)
