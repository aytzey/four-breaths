# The craft: how it works and how to add to it

Code: `Core/Craft.h` (the types, read it first), `Craft.cpp`. Everything the player can find is data: `goods.json`, `techniques.json`, `compounds.json`, `traits.json`, `blueprints.json`. Nothing here needs a compiler: change the file, run `tools/test.sh crafting`. A wrong word in the data is printed with the entry it stands in.

## The path of a matter

`begin(mix)` makes a `Substance` out of up to four goods: eight qualities (0 to 10), shares of the twelve families, form, heat, wetness, colour, breath of the four folks. `apply(substance, {technique, strength})` answers with what would come of it, or with `why` it cannot be, and changes nothing: call it for the preview as often as you like (about 1 µs). A save holds only the mix and the steps; reading it does them again.

A step looks up the first rule of its technique that holds for the **main** family. That rule leads: it may refuse (`no`), it sets the form and the marks. Every other family in the mix adds its own rule by its share. Strength 1, 2, 3 counts 1, 1.8, 2.5; doing the same again brings less each time. Matter has room for 24 points of quality (32 once it has a name), so whatever a step brings pushes something else out: nothing is good at everything.

What the hands have to know, and the rules teach by refusing or by going wrong: wet clay cracks in the kiln; only glowing steel takes water, and then it wants a gentle heat; cold glass does not hear a breath; leaves have to be beaten before they spin; stone melts at the greatest heat only.

## Names

A substance becomes a **compound** when the last step ends its pattern and shares, marks and qualities agree. If several hold, the one that asks for the most wins. Every compound is a good too: `Town::keep` puts it into the store, and from there it goes back on the bench for the next stage (up to four). `near()` tells what was nearly made and what was missing; without its main matter (a share of a half or more) nothing is near.

**Fit** (`fits`, `wish`): goods from the store reach 52, worked matter 70, named matter 100, less 10 for every step after it got its name, less 12 for every point a wanted quality is off. An item is the mean of its parts: from 40 journeyman's work, from 65 master's work, from 88 a masterpiece. So a masterpiece is always made of finds. The town reads from the blueprint what an item is for (`serves`, `makers`, `helps`, `monument`) and from the item what it gives off (`light`, `sound`, `scent`, `love`).

**What things are called** (names and tone: `docs/ENGLISH.md`). Matter without a name is what was done last and what it is of: "Hammered Copper", "Baked Clay and Sea Salt", "Ground Black Sand Blend" when that would be more than five words. A piece is called by `assemble`: a trait, what it is of, the thing. What it is of is the union of its breaths with its first part ("Singing Mist-Glass Chime"; only stone, clay, glass and wood are told), without a union the first part's find ("Moonlit Cloud Paper Kite"). If neither can be told there are two traits, in English order (`place` in `traits.json`: 0 opinion, 1 weight and body, 2 warmth, sound and scent, 3 light, 4 color, 5 what was done to it). No word is said twice, also not as part of another (`echoes`: "Sunny" and "Sun", "Emberstone" and "Root Stone"), and there are never more than five words or 36 letters. Compounds are matter: "some Moon Glass", never "a Moon Glass".

**The book**: techniques open with the bond of their folk (15 to 27), union techniques one after the other (32 to 51) with both. `hinted()`: riddle and shadow of a compound show when its bonds are there and all its techniques are open. It may be found before.

## Pace

`tools/pace.sh` plays the first ten real hours of eight valleys at the pace of a hand (`Tests/pace.cpp`): one who hurries (4x), one who builds and looks, one who crafts. It works at the bench with the real functions, errs, and follows what the bench answers. A row is what was new until then, the longest silence, the most new things at once, and what lay open. `pace data <who> <hours> <seed> <seed> log` tells one valley, `pace data riddles` which finds a hand cannot make out from the hint and `near()`. `tools/test.sh pace` keeps the goals of the first evening.

What holds it together: a bond grows more slowly the higher it is (`Town::closer`), and each folk's openings lie one to four points apart from 13 to 86, no two folks at the same number where it could be helped. So whatever is added goes into a gap, never beside another opening of its folk; what makes a matter opens before what needs it (`crafting` holds this). The heart of a monument needs finds of 85 and more for every part, so whatever those are made of has to come from the valley itself; visitors only bring the rest (silk was such a wall). A wish asks only for what can be had (`within` in `Story.cpp`), and goods that were found count as seen, so they can be laid on the bench for the next stage at once.

## Adding

**A compound**, below everything its example needs; `note` is one witty line, `hint` a riddle that can be solved, without numbers:

```json
{"id": "su_celigi", "name": "River Steel", "folk": "kor", "with": "akar", "bond": 10,
 "note": "Learned it in the fire, memorized it in the water.",
 "hint": "As hot as it gets, a few blows, then straight into the water. In any other order you just have wet iron.",
 "of": [{"good": "demir celik pota_celigi", "min": 0.7}],
 "steps": ["tavla3", "dov", "suver"], "not": "catlak",
 "gives": {"sertlik": 2, "tini": 1.5, "isilti": 0.5}, "color": "#8FA6BC",
 "example": {"mix": {"celik": 2}, "steps": ["tavla3", "dov2", "suver2"]}}
```

`firinla` any strength, `firinla3` only that, `firinla2+` or more, `firinla1-2` between. Two other steps may lie in between. In an example `"tavla3!"` is a step whose breath is called instead of done with the tool (`Step::called`): it leaves the mark `called`, and saves write it the same way. The four matters of calling ask for it with `"has": "called"`. `of` counts shares: of goods, or of families (`{"family": "tuz bitki", "min": 0.1, "max": 0.3}`). Also: `has`, `not` (marks, `MarkIds`), `form`, `props` `{"isilti": [5, 10]}`, `mark`, `to` (form), `family`, `dye`. The example proves that it can be made and is what the good is like. Its picture is `icon <id>`, like that of any good.

**A rule** goes above the more general one: the first that holds is taken. `of` (families, `*` all), and if needed `form`, `with` (a family that is there too), `has`, `not`, `heat`, `wet`, `dye`, `power` as `[from, to]`, a single number is "at least". Then either `no` (the friendly refusal: say what to do instead, in 80 letters) or `add` (eight qualities in order: sertlik esneklik agirlik sicaklik isilti tini koku oz), `to`, `mark`, `clear`, `wetTo`, `tint` and `color`, and always `says`.

**A good**: `props` for the eight, `wet`, `dye`, `marks`; `"bench": false` keeps finished things off the bench. Ids never change.

**A technique**: `more` and `less` are whole clauses ("the kiln should be hotter"), `miss` is what "it still needs" ("a turn in the kiln"), `done` stands before the matter ("Baked").

**A trait**: an adjective that can stand before any piece; of a `group` only the highest `rank` sticks; `place` see above.

**A blueprint**: `want` `8` about, `"8+"` at least, `"3-"` at most; `forms`, `family` what may lie there at all.

`Tests/crafting.cpp` then holds it to this: every compound can be made from goods that can be had and is not hidden by another, every blueprint can become a masterpiece but not from raw or nameless matter, no slot is content with more than a sixth of all compounds, every compound is good for a slot or for another compound, every trait is found somewhere, saves bring back the same, every text is plain English of the right length (names under 24 letters, notes up to 90, reasons up to 80), and names of pieces are well formed.
