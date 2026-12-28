# First Winter: how phase 1 is built

The rules behind `docs/SURVIVAL.md`, close enough to write code from. Numbers are a start; the test players decide them in the end (`Core/Tests/winter.cpp`). Data types: `Core/Life.h`. Time: a day is 24 hours, an hour is 15 seconds at 1x.

## Units

- One **load** is what a grown person carries. A pile counts in loads. Goods say in `data/goods.json` how many portions a load holds (grain 16, bread 12, roots 10, smoked food 16, fresh fish 8) or what else it is good for; wood is counted in loads as the fires eat it, water in loads of 12 portions.
- Heaps of one good merge when they lie on the same tile or in the same building and differ by less than .2 in `fresh` and `wet`; the mixture has the average.
- What is **promised** is never stored: it is the sum over the tasks that hold it, for fetching and for the place where it will be put down.
- A fire stores loads; how many hours they last is worked out from its state.
- 400 people are the measure of phase 1: a step of one game minute under 1 ms on average and under 4 ms at worst. Common goals (barn, oven, hearth, stream) have one shared map of distances each; single ways are for the rest. Nobody looks at everybody: there is a grid of who is where.

## Who writes what

`Town` stays the facade and the game on `main` stays playable: new state comes in as members (`t.fields`, `t.piles`), behavior lives in free functions, one file for each part, and each part saves itself. `store` stays as a sum that is only read; goods move through `take`, `put` and the tasks. The new game writes its own save file; saves of the calm version are neither opened nor touched.

| Files | Owner |
|---|---|
| `Life.h`, the order of the hour, `Goods`, `Work` (tasks, hands, hauling), `Walk`, save hooks, `because(...)` | sehir |
| `Elements` (weather, fields, fires, loose fire), then the costs of `Calling` | vadi |
| `Yards` (fields, woods, stores, gathering), `Lives` (needs, ills, households, births, leaving, death, graves) | ocak |
| `Customs`, `Rites`, `Count`, `data/peoples.json`, `rites.json`, `causes.json` | zanaat |
| `Tests/winter.cpp`, the numbers | the manager |

## The order of an hour

1. **Weather**, a pure function of seed, day and hour (never saved): cold, wind, rain and sun follow the year, with a character drawn for each year (dry summer, early frost, still winter, wet harvest). Known two days ahead to the core, so that signs can be shown.
2. **Fields**, one whole field each minute, in turn, so that no step has a jump and the map has no seams. Everything spreads to the four neighbors only, by a fixed share.
   - *damp*: rain and thaw add, sun and wind take, downhill neighbors receive; black rock lets it through fast. *water* beside river and pools rises with thaw and long rain. *snow* falls when cold is above .5, thaws below.
   - *lee*: from the wind's direction, over a dozen tiles: height, woods, buildings. Only when the wind has turned.
   - *fire*: every fire gives by state (embers .15, low .4, burning .8, fierce 1.2) inside its building; walls lose by cold, wind × (1 − lee) and wear; the stone foot takes in half of what is too much and gives it back over 8 hours. In the open: a third of it at 2 tiles, nothing at 5.
   - *smoke*: from fires, green wood five times as much as dry, charcoal nearly none; carried by the wind, sinks into hollows when it is still.
   - *depth, strength*: hard rain on bare slopes and storm on bare dry ground carry depth to the lower neighbor; fields only through crops, ash and rest.
   - *foul*: from sick rooms, dead bodies, wash water, rot; goes downhill with the water, fades in five days.
3. **Fires** eat (loads of wood: fierce 1 in 3 h, burning 1 in 6 h, low 1 in 12 h, banked 1 in 24 h; draft up to double; green counts half, charcoal double) and change state. An unminded fire in a building: goes to embers when nobody adds fuel; burning or fierce ones without a minder throw sparks, rarely, more in wind. *blaze* takes the *fuel* of its tile and jumps to neighbors with fuel, downwind first, never over two tiles of bare gravel unless it storms.
4. **Goods** age: fresh food 3 days, bread 4, smoked 40, grain 60 dry and 15 damp, roots 25 in frost; wood dries in 5 days with lee, sun and air between, and gets wet in rain without a roof.
5. **Bodies** (below). 6. **Causes** are written where a state turns bad, never afterwards by guessing.

### Causes

`Cause::key` is an entry of `data/causes.json` (128 keys; the list of keys is the file). Each has `says`, the sentence; `would`, what would have helped; `element`, for counting; `ours`, copied to `Cause::ours`: an order or an omission of the Keeper; and `from`, the keys it can come from. No key comes from itself, also not by a detour: whoever is ill does not cause the wood pile that made them ill. The chain stops there, and the story has an end (`Core/Tests/causes.cpp`).

- **Which one is written**: what was decisive. If several were, the first in `from`: what the Keeper could have changed stands first, the weather last.
- **Places in the text**: `{ad}` the person; `{yer}` the building or yard, with its article or its people ("the lower field", "Korrin's house"); `{mal}` the good in small letters; `{n}` is `much`, always 2 or more. The first letter of a sentence is made large by whoever writes it out.
- **`then`** instead of `says` when the sentence before was about the same person: "Rensa died of cold. They hadn't been warm for days."
- **`would` is a promise**: before one is written, the first winter is run with it. "Fewer orders on the coldest days" sounded right and changed nothing (careful, 20 valleys: 118 people badly cold, with it 107 to 119; ringing them to the fire at noon 142). What did: 120 loads beside the Common Hearth on day 14 (139 to 41); the same loads 22 steps away 108. Whoever comes home from the woods brings a load of it (`homeward` in `Work.cpp`), which is not enough for `out_long` to promise it.
- A panel shows the first four sentences and asks "and before that?" for the rest. `would` belongs to one link: it is shown for the one that is pointed at, else for the first `ours` in the chain.

## Work

- Every building and every yard has places and asks for `hands`. The Keeper sets the number and the urgency (0 when there is time, 1, 2 first of all). Whoever is asked for is chosen by nearness, skill, strength, and by where they were yesterday; nobody runs across the valley for one hour. Everybody else is a **free hand**: carries, builds, gathers, repairs, digs graves, by urgency and distance.
- Work is a list of small tasks (fetch, bring, till this tile, fell this tree), each held by one person, given back when they fall ill, sleep or die. Things promised to a task cannot be promised twice. A person looks for the next task near where they are, only when they have finished: never everybody in the same step.
- Working day from first light to dusk; with light nearby until two hours later. Strength × skill (1 to 2) × tool (1 to 1.5) × road and mud. A person carries one load; a sledge three on snow and on paths.
- The Watch Iron calls everybody within hearing to one thing (loose fire, flood, one building).

## Bodies

- A grown person needs 2 portions a day (lean 1.5, thin 1; children half, old three quarters), 2 of water, 7 hours of sleep. *fed* full lasts two days without a bite; then hunger grows by .2 a day, faster in cold. Whoever eats every day settles at what the bowls are worth and does not die of it: lean ones leave four fifths of the strength, thin ones half.
- *warm* = fire that reaches this place against the cold of the hour, clothes, how many sleep in the room (each +.05, at most +.3), work done. Below .5 the cold grows. No two bodies bear the same (.5 to 1.5, by `Person::id`): without a fire the first dies after a day or so, half a day later most still live, the last after four.
- Every ill grows from a cause and fades when that is gone, slower in the weak. Above .4 one works half, above .7 one lies down, at 1 one dies within hours. Lung: smoke, damp, dust. Belly: foul water, spoiled food, gray bread; it costs days, but by itself it kills only new and old ones. Fever: jumps between people who share a room, an oven line, a sick bed; more in still air. Grief: kin, two to six days.
- The sick are carried to the Sick Room or lie at home, with somebody from Care if there is one: water, broth, fire. That alone halves most ills.
- Births: households with a grown pair, trust above 50, food for ten days; one or two a year for 24 people. New ones and old ones bear a third less of everything.
- Newcomers: a boat in summer when trust is above 55 and there are beds; 3 to 8 people, with their own stories and mouths. The Keeper says yes or no.

## Trust, leaning, customs

- **Working day**: from first light (5.5 in summer, 7.5 in winter) to dusk (20, 16.5), day by day a little longer or shorter; two hours more where there is light. New ones do not work.
- **Bowls**: 2, 1.5 or 1 portion for the grown. With *children first* the small ones are one step better off than the order, with *workers first* the young and grown are, and children and old ones one step worse. Nobody drinks less because of an order.
- **Hearths at night**: with *every second one* the nearest houses pair up, coal-kin rather than others, and sleep where there are more beds; with *one for all* everybody lies around the Common Hearth. Workshops and the oven are out at night, the Sick Room burns when it is staffed. A house keeps embers until the morning; the Common Hearth has no walls, so where a quarter of the town sleeps around it, it burns low through a night of frost (`underAsh`: .8 loads instead of .4), as long as wood lies near and all of it lasts until the thaw. Who sleeps where is settled at 15:00 and stays so until the next day (`nightHome`, `keptAtNight`).
- **An order** of the Emberfolk holds from the next full hour. Until then it can be changed or taken back for nothing, so one may try things out while the game is paused.
- Trust 0 to 100 starts at 60. Each change has a line and a cause (rations cut −4, kept through a bad week +2, a dead one without fire −6, a child dead of hunger −12, Ember Night with everybody +5, the Tally was right +3). The rest: hungry or cold people −3 a day for all of them, less for a part, and for hunger with the bowls that were agreed at the Tally (until the next one, if the promise was kept) at most −1, and the less the less trust there is, so that it never takes all of it; the town counts itself at the thaw, +15 with everybody there who saw the first day of winter, a fifth of the town missing and it is nothing, never above 75; a death with something of ours in its chain −3; when more than a tenth of the town has died within three days they cost trust whatever the reason, from four in ten on each its part of 100 (half the town, half the trust), and after such a winter the Tally was not right either; the dead who wait for spring −2; a warm and full day +.5 up to 75, not when somebody has been cold since the evening before; the rows at sunrise +.2; a quarrel settled +1, left alone −1; hidden food that is found −1.
- *Leaning* −1 ash side to 1 flame side, for everybody, from the seed; hunger and cold in childhood push it down for good. An order pleases one side and annoys the other; what is annoyed counts double when the order goes wrong.
- Below 40 food is hidden (a tenth of what each house gets, found when somebody of it dies or leaves). Below 25 households pack.
- Proud households (one in two) do not report. The core knows; the warning names what can be seen.

## The Tally

(`Reckoning` in the code.) Every hour, so that the bar and the Tally say the same and one sees the fires eat: food, fuel and water against mouths, rations, hearths and the known course of the year, day by day until the first field can be eaten from. Weather is taken as an ordinary year's. On day 13 it becomes a gathering with the three counters (10 to 13 o'clock, everybody for the last hour); from then on the promise of rations binds trust until the first day of spring: thinner bowls than promised cost 4, the second time 8; better ones cost nothing.

It says how far one gets with **what lies there and stands in the fields**. What free hands may still find is not in it, nor what the kiln would still turn into charcoal. Grain counts as the bread it becomes when somebody bakes; what still stands counts from the day it is carried home, less what falls until then; seed is left out; wet wood counts half; a building site has already taken what it still wants. In spring the thread hangs at this year's harvest, from autumn on at the next one. The ordinary year is the mean of six other ones in the same valley. The Count sees six days beyond the harvest and at least to the thaw (`Reckoning::sees`); a number that reaches that edge means "more than that". Wood is counted for the winter that comes, not for the mild days before it, and as long as there is no hearth, for the one they will need. From day 8 to the fourth day of spring the nights are those the fires really get (`fuelNights`, `tonight`): what lies in a building or within 25 tiles of a hearth counts in full, what lies 35 or more away only as fast as it is carried in, until the frost a load a day for one back in four, from day 15 on no more than really came in from out there in the last two days (`Word::hauled`; what goes into a building site doesn't count), and between 25 and 35 tiles it fades over; the Tally names both. `fuelAll` is all of it wherever it lies, and the lines that send people to fell go by that. `countSays` is the sentence at the top.

**The morning warns** (`warn` in `Count.cpp`), and always with what can still be done that day. The woodpile: on a winter morning when all that burns, the beams in the building sites too, would not feed the fires until the next one; not again within three days unless there was enough in between. The store: once a year, on the morning after the Tally, when the bowls are still full and it will not last until the harvest. Counted in the first year of 20 valleys: careful towns heard of the wood once and never of the food. After all of the 40 warnings about wood in careless ones a hearth went out within a day, and after 36 somebody was really cold within two. Hunger comes later than that: after none of 20 within two days, after 14 of 20 before the harvest.

**Somebody is freezing** (`countHour`), between the empty woodpile and the first grave: at any hour, once until everybody is warm again, when the first grown one is at .4 of what kills and what burns won't feed the fires tonight, or, when it would, at .5 and from the second day on that they haven't been warm. Who and where, how many haven't been warm since yesterday, and the one thing that still helps: everybody to the Common Hearth if the wood lasts one fire until morning; else the building to take down, nobody's bed first, and for how many nights its beams burn. If there is wood, it says instead what keeps them cold: the fires when half the town is, else the person's own chain of causes; the advice line goes on then, and should the wood run short after all, that is said besides. A caller and the hot ground are not proposed: a calling moves half a load off a fire that isn't there by then, and nobody can be sent to the vents. Counted in the first year of 20 valleys: in all 20 careless towns it came half a day or more before the first death from cold, and once in each; with a player who then did what it says 16 people died of cold instead of 196. In careful ones it came once, where nobody died, but four of 24 were half dead and the wood was out. Beside the wood it spoke in 26 of 40 careful towns and in 24 of 40 that only follow the line: in 16 and 19 of them somebody was at .7 within two days, and nobody in the 80 got that far, or died, before a word had been said. From .4 on it would have spoken in 32 and 28, for the same 16 and 19.

**The end** (`Town::ending`, `lastGone`; words in story.json, "ending"): when the last one is dead or gone by boat the core keeps the day, who it was, how many died and left, and up to three causes with what could have been done: the last of each grave's chain, counted, and when all began with the same, also what came just before it. After that `tell`, the hint line, the requests and the hours of the living are silent; weather, fires and goods go on. A save from before this that holds nobody gets its ending on reading.

## Rites

A rite has a place and an hour (`Town::rites`, texts and numbers in `data/rites.json`); whoever is near and awake when it ends was there, and trust grows by their share. They set out as early as their way is long, the hungry too. The Keeper is asked in the morning (`Town::requests`) and may say "not now", which costs trust; without an answer it takes place as it always did. The bell breaks it off. Built so far: the Tally, Ember Night (day 18, 17 to 18 o'clock; whoever has a cold hearth goes home with a coal, and the two houses are coal-kin), the rows at sunrise (an hour before work: lungs get better, callers who stay away get worse with fire; not in a storm), quarrels, the farewell to the dead. A quarrel is about something the town has just decided or lacks; it needs a yes, or it goes on. Births, weddings, first pieces and strangers have their entries and wait for their turn.

## Yards

Drawn by brush, up to 200 tiles each. **Field**: till (.4 h a tile), sow (.15 h, days 1-5 barley and beans, roots any time near the vent), tend twice, ripe 10 to 11 days after sowing for barley (cold nights hold it back), harvest (.3 h) within 3 days or it rots. Drier than .15 a tile is *thirsty*: below .1 it loses each hour, and it withers when little of what has grown went well. When a tenth of a field is thirsty a notice says so once (`Yard::thirst`), and its card counts the tiles and the days until the first wither (`lasts`). Only a field that comes before all else gets water: its hands fetch loads at the stream and pour them on the driest tiles, a load wets one tile by .5 and the four beside it by half of that. Yield = crop × strength × depth × how damp suited × tended; barley on the best soil 8 portions a tile, in an ordinary field about 5 in the mean of eight valleys (4.2 to 7.4; `yield` in data/crops.json is what it would be if nothing went wrong), beans less than 4. A grown person needs 8 tiles for a year of full bowls, and one portion of each tile is the seed of the next year: once that is put aside, 8 tiles are little more than lean bowls. Land begins to matter at some hundred people. A field shows strength and depth as "good for so many more harvests like this one". **Wood**: fell what is grown, plant again if wanted, never where spared; woods seed themselves slowly. **Store**: 3 heaps a tile, no roof. **Drying**: racks; needs sun or wind. **Burial**: one tile per name, tilled by the household. Nothing is ever built on it: "Somebody lies here."

**Gather** ("patch"): bushes give eggs (spring), berries (summer) and herbs (both), trees mushrooms (autumn) and brushwood (all but winter); `Grounds` in Yards.cpp says how much under each. **Fish** ("fishing spot"): tiles within two of the water, all year. Their hands bring twice as much on one way as somebody who strays about, and don't wait for hunger. The limit lies in the ground itself, plant by plant and tile by tile (`Town::bare`): picked clean is picked clean until the next season, also when the place is rubbed out and drawn again, and a second one farther away has its own. One good can be asked for first. They stop when more lies about than gets eaten before it spoils; what hangs on racks isn't counted. The nets of a Smoke Loft go to a drawn bank first.

Gathering without a yard, within 30 tiles of a home by free hands: brushwood, herbs, berries (summer), mushrooms (autumn), eggs (spring), fish at stream and shore all year, under ice through a hole and a third as much. The hands of a Smoke Loft go out themselves with nets, three times as much in an hour, one load at most; the water has no more in it for that, a little over a quarter of what 24 people eat. **Free hands live from day to day**: they never fell a tree and never lay in provisions unless somebody ordered it. **Under snow nothing is found on the ground.** And from the first day of winter until spring the land gives no brushwood and no fallen wood at all, snow or not: what still lies there is frozen to the ground. Winter is lived from what was stacked before; one of the old ones says so two days ahead.

## Buildings of phase 1

As listed in SURVIVAL.md. `data/buildings.json` marks them with `"phase": 1`; the rest is not shown. New fields: `hearth` (true: has a fire), `beds`, `room` (heaps it stores, and what), `hands`, `wear`, `burns` (0 stone to 1 timber), `lee`. Prices in things that lie somewhere: builders carry them there first.

What is offered has to make a difference in the core. Whoever adds a building adds its line here; a building without one gets `"phase": 2` and waits (the test `fields` catches those that ask for hands and have no work for them).

| Building | What is different when it stands |
|---|---|
| Common Hearth | warms everybody; whoever has no bed sleeps beside it |
| Ember House | a fire and 5 beds |
| Ember Court House | a fire and 10 beds; needs charcoal and glass |
| Storehouse | a roof over 120 loads: damp grain keeps a quarter as long |
| Wood Yard | a roof over 80 loads of fuel; logs are sawn there. Only what is tidied away comes in, 1 or 2 loads: the wood that burns is 2 ± 3 (Careful) and 5 ± 4 points (Newcomer) drier than without one, and nobody is measurably warmer. So no line asks for it |
| Cistern | 16 loads of water, a week for 24 people, that nobody has to draw; see "Cistern" |
| Oven House | bread: more portions from the same barley, more still with gray bread |
| Smoke Loft | fish that keeps 40 days instead of 3 |
| Sick Room | 6 beds; whoever is looked after gets well sooner |
| Charcoal Kiln | charcoal: burns as long as two loads of wood and hardly smokes |
| Glassblower | glass for the Ember Court House |
| Lantern Post | light to work by, up to two hours after dusk |
| Workshop | opens the bench |
| Smithy | iron, copper and steel, for the bench only: no house needs them yet |

**Cistern** (`Core/Cistern.cpp`). It belongs to water: at most 12 tiles of channel from the stream or a pool, where each metre it lies above the water counts as two tiles, or 40 tiles of slope whose rain runs into it (`Lie::down`). Anywhere else the ground refuses it and says why. It fills by itself and nobody carries into it: a channel brings 16 loads a day divided by its length, a slope what rain and thaw bring. While it is colder than .5 the channel stands still; what is in the cistern stays usable. 24 people drink two loads a day, so a channel of eight tiles just keeps up, and 16 loads last them a week. While holding one the hand says how fast it would fill there. One from an old save stays where it is and lives on rain and snow. Measured on 40 valleys each with Careful and Newcomer (as they were on 4912e9e) to day 44, against the same towns that never build one, in hours a day the whole town spends on water (± two standard errors): Careful carries 3.1 ± 2.0 less in days 25 to 35 and 7.7 ± 3.5 less in days 36 to 44, of about 24 and 30; Newcomer carries no less, but draws 0.4 instead of 1.8 in days 25 to 35. In the first winter it hardly matters: Careful saves 1.9 ± 1.5 in days 16 to 24, and only one town in five has one by then. The old one, which was carried full, cost Newcomer 5 to 9 hours more than none. It saves nobody's life: nobody died of thirst in any of the 320 games and deaths don't differ, because on Honest the stream is frozen for only 4.4 hours of a winter (400 valleys).

**Tried for drier firewood, and left out.** Each was measured to the thaw with Careful and Newcomer in 40 valleys each, valley against valley, ± two standard errors. The Wood Yard's row is on 64a65cb, the others on 0d7c74e. None of these warmed anybody, though wet wood gives half its heat; why not hasn't been looked into.

| What | Burned wood, points wetter or drier | Person-days in the cold |
|---|---|---|
| Whoever carries wood to a fire goes up to 30 tiles further for dry wood (branch `trocken`) | −9.3 ± 3.2, −2.0 ± 3.1 | +0.4 ± 1.7, +1.6 ± 1.2 |
| The same, and whoever tends the fire too | −11.7 ± 3.9, −3.6 ± 3.9 | +0.4 ± 1.3, +0.3 ± 2.0 |
| The Wood Yard asks for 40 loads itself, last of all and never in a hungry town (branch `yard`): 1.5 and 9 loads more lie in it | −1 ± 1, −3 ± 3 | −0.1 ± 0.4, −0.3 ± 1.1 |
| The Wood Yard asks for logs until there are sledges (branch `kizak`): 0.6 sledges more | 0.0 ± 1.1, +0.1 ± 1.3 | +0.2 ± 0.4, −0.1 ± 0.7 |

Waiting (`"phase": 2`), an old save keeps the ones it has:

| Building | What it lacks |
|---|---|
| Fog Net | brings no water |
| Watch Iron | calls nobody to a loose fire |
| Teahouse | nobody goes there |
| Tea Roaster | nobody drinks its tea or eats its peppers |

## Verbs of the town

The views change the town only through these; each answers "" or why not, in words for the player. Old ones for building, paths and the bench stay as they are.

- `start(defs, craft, seed, people, landing, hardness)`: people as `Folk`, landing 0 to 2 (`Land::landings`), hardness 0 gentle, 1 honest, 2 harsh.
- `draw(kind, tiles, into)`: a yard, new or added to one; `rub(tiles)`; `setCrop(yard, crop)`; `setSpare(yard, yes)`; `setTakes(yard, goods)`.
- `ask(place, hands, urgency)`: for a building or a yard.
- `decide(customs)`: takes effect when the people's way of deciding says so (`Town::decided`: what, from when, who is against it).
- `light(building, from)`: from whose coal, or -1 for a struck fire. `call(...)`: as before, with a source.
- `ring(x, y, what)`: everybody within hearing to one thing. `answer(id, yes)`: newcomers, a rite, a quarrel, a request.
- Read only: `count()` gives the Reckoning, `why(what, id)` the parts of any number shown, largest first, `chain(cause)` the sentences behind a trouble.

A people is an entry in `data/peoples.json` and a few rules in `Core/Customs.cpp`: household form, who owns what comes in, how an order takes effect, work clock, fuels, foods, rites. Nothing else in the core may ask which people somebody belongs to.

## What goes away for now

Bonds, wishes, visitors, chapters, elders of the other three peoples, breath points of buildings. They stay in tag `calm-1` and in the data; what returns, returns later in the new rules. The bench, the notebook, the callings, sky, water, plants, animals, music stay.

## The advice line (`storyAdvice` in `Story.cpp`, sentences in `data/story.json`, "winter")

One or two sentences at the lower edge: what matters most now, why, and a click that brings the page or the tool. **What the player can do comes first, the reason second**, and "free hands do it" is never the whole answer: whoever reads the line wants to decide something, not to hear what the workers do anyway. The first entry of the list that is due and not done is said, so the order in the file is the order of importance: hearth, field, wood, food, hands for the wood, a field that dries out, what a house waits for, beds, then what a grown town needs, then the Tally. An entry has one condition (`build`, `beds`, `yard` with so many tiles for `each`, `trees`, `share` (hands for the wood), `idle` (a workshop it has asked for, without hands; `of`: only while there is some of this to work on), `tighter`, `looser`, `home` (hands in a wood more than 30 steps out), `dry` (a field has said that a tenth of it is thirsty, water is in reach, and it has hands but does not come before all else yet), `food` (it ends before the next harvest: a Fishing Spot, then a Gathering Patch, then more hands for both), `waits` (houses that are being built lack this: a pit of as many tiles as loads are missing, at least `tiles`; another one when the first is dug out and takes days until it gives again, three at most and none in the frost; hands for it; then which of them comes first)), and may have `from` and `to` (days of the year, counted from 0), `sites` (only while fewer are being built), `short` with `by` (only when wood or food ends so many days too early).

A sentence that asks for something also says where that is done, in the words that stand on the buttons (`docs/ENGLISH.md`): the click brings it, but whoever does not click has to find it, too.

It has to lead, not only to talk: the test player Newcomer knows nothing but this line. Whoever changes a number of the game or an entry runs `tools/winter.sh` and looks at that row; what makes no difference there does not belong on the list.

When the line asks for a house whose wood is more than two nights of fire, it says so behind it (`cost` in `data/story.json`).

A patch, a fishing spot, a wood and a pit get two hands when they are drawn, so nobody is there only when the player has taken them away: the line asks for them back only where the town lacks what the place gives.

**A field dries out** (Newcomer, Honest, 320 valleys to day 24, each against itself, on c0276063, ± two standard errors): 12 ± 3 tiles fewer wither, 142 ± 23 portions more in store on day 15, 28 ± 7 person-days of hunger fewer. 48 dead without the line and 51 with it: no difference. The field stays before all else for the rest of the year, which costs nothing that shows.

**The store ends before the next harvest** (Newcomer, Honest, 80 valleys, each against itself, on 2c170700, ± two standard errors): days of hunger by day 31, all people together, 261 instead of 289 (−28 ± 15); portions in store at the thaw 368 instead of 340 (+28 ± 12); wood at the thaw 172 loads instead of 186 (−14 ± 7), because four people fish and gather; dead by day 31 4 instead of 17 in all, which proves nothing yet. It makes no difference whether it is said before the hands for the wood or after everything else. Before that a town could starve while the line spoke of an oven that nobody worked at and that had no barley.

**Houses that wait** (Newcomer, Honest, valleys 1 to 10, the first 20 days, hour by hour, ± two standard errors). Since pits are drawn, free hands bring half as much stone and clay; without the line whoever doesn't know that builds less.

| | Hours in which a house waits for stone or clay | Hours in which the line says nothing | Finished buildings on day 20 |
|---|---|---|---|
| before the pits (4912e9e) | 59 % | 94 % | 8.2 |
| with pits, without the line for them | 88 % (+139 ± 59 hours) | 94 % | 7.4 (−.8 ± .7) |
| with both (025278ad) | 61 % (−127 ± 80 hours) | 92 % | 8.0 (+.6 ± .6) |

Beds are the same in all three. By the thaw nobody more or fewer is dead and there are 150 loads of wood instead of 174 (40 valleys, a35575a3).

A size in the sentence and a second one when the pit is dug out (0b9c0607 against 04f2c349; hours and buildings in ten valleys, wood and the dead in 40 up to the thaw):

| | Hours in which a house waits | Finished on day 20 | Dead | Wood at the thaw |
|---|---|---|---|---|
| the line without a size, a pit of 12 tiles | 63 % | 8.0 | 2 | 166 |
| 12 tiles all the same, a second pit when the line asks for it | 54 % (−48 ± 39 hours) | 8.2 (+.2 ± .4) | 2 | 161 (−4 ± 6) |
| 20 tiles or more, and a second pit | 60 % (−19 ± 34 hours) | 8.1 (+.1 ± .4) | 0 | 155 (−10 ± 9) |

It is in because it tells the player what to do, not because more gets built.

**Tried for the frost** (Newcomer, Honest, valley against valley, dead per valley by the thaw, ± two standard errors):

| What the line says | Dead | |
|---|---|---|
| from day 15, hands off a wood more than 30 steps out | .04 instead of .09 (−.05 ± .07), 160 valleys; 7 dead instead of 15 | in; never worse on the whole, but not proven to be better |
| the same from day 13 | no better than from day 15, 80 valleys | out |
| "fewer fires" before "more wood" from day 10 | nothing changes, 80 valleys | out |
| no "fewer fires" while anybody has no bed (on cfda680) | .81 instead of .19, 80 valleys: every house kept its own fire and the hearth went out | out |
| a Storage Yard for wood beside the hearth from day 8 (on cfda680) | .15 instead of .19 (−.04 ± .16), 80 valleys; 10 loads lie at the hearth instead of 9 | out |

## Test players (`Core/Tests/winter.cpp`)

Idle, Careless, Careful and Newcomer of SURVIVAL.md, written only with Town's verbs and only with what a player can see. One year for one seed takes under 2 seconds; seeds run side by side. The table they print: people, dead by cause, left, food and wood on day 15 and at the thaw (day 24; `DAYS=31`: at the second barley), trust, share of the four elements in all troubles. That table is the measure of every change of a number. `tools/winter.sh` prints it for 20 seeds in under a minute and says what does not hold yet; `tools/winter.sh careful 1 7` tells one year day by day, with every death and its reasons.
