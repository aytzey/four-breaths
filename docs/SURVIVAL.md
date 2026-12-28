# Survival: a town that lives by fire, water, earth and wind

The user's decision of 27 December 2026. This page is the authority for the new game; where `docs/TASARIM.md` says otherwise (nobody dies, goods are only counted, hauling is for show, four peoples from the first day), this page wins. The calm version before it is kept as tag `calm-1`. Unchanged: the look (`docs/MIMARI.md`), the words (`docs/ENGLISH.md`), how a breath is moved (`docs/CALLING.md`).

What was asked: mechanics as deep as the deepest town simulations; the player chooses the people and the valley, the others come later; staying alive is a real question; no copy of any game; the effect of **fire, earth, water and air** on such a world thought through to the end; peoples whose culture grows out of their element.

## The game in five sentences

Some two dozen people come into a cold valley with what they can carry; with the Emberfolk it is one live coal. Everything they need is a matter of four elements, and none of the four can be had without paying in another. You decide where people live, what they do, what they burn, what they eat and when; they do it with their own hands, at their own pace, and some of them die. Whoever survives a winter knows more, has more, and owes more. Later the other three peoples come, and each of them makes the town stronger and harder to run.

## The peoples

A people is not a color and a character: its food, house, law, feast and flaw follow from what its land has too much of and what it lacks. All of it, with the rule of the game behind every custom, is in **`docs/CULTURES.md`**; choosing one of them and a valley, and the first year of each, in **`docs/BEGINNINGS.md`**. In one line each:

- **Emberfolk**: fire is never owned, only kept. Much fire, little soil, water and wood. They practice at sunrise, measure everything and admit nothing.
- **Stonefolk**: whoever digs, digs for somebody else. They build walls, bake their permits in clay, think furthest ahead and cannot change their minds.
- **Tidefolk**: water lends. They live by moon and tide, divide before they speak, and leave without a quarrel.
- **Windfolk**: what one person cannot lift, one person cannot have. They ride where the flock goes, carry everything for everybody, and are away when needed.

That is also the order in which they are built. **A people is data plus a few rules of its own** (`data/peoples.json`): whatever is written for the first one is written so that the next only needs its entry. One that is not finished is not offered.

Whichever people begins, the others come only when their element does well in the valley, and bring their needs along. Two peoples in one town first cost something and then find what neither had.

## The look stays

The mechanics may be as deep as in the great town simulations; **the picture has nothing in common with them.** What was approved stays: the painted three-dimensional valley, mist and paper, the four shapes, whole buildings with a face, people one recognizes, a camera that goes down to the doorstep.

- No map of tiles seen from straight above, no visible grid, no tiny figures as dots, no rooms painted out of floor and wall squares, no furniture set piece by piece, no walls of small grey icons and numbers.
- A drawn field, wood or yard has soft edges that follow the ground, furrows, fences and stacks; its tiles are never seen, not even while drawing (a brush of light on the grass).
- What a simulation shows as a number is seen here first: smoke, snow on a roof, the height of a wood pile, the color of soil, how somebody walks. Panels are paper and few; tables open only when asked for, and look like a page of the Tally, not like a spreadsheet.

## The four elements are the ground everything stands on

Not points, not magic, no decoration: four things that lie on every tile, move, and act on each other every hour. **Each can be seen without opening anything**; the overlays (one key each) only say it more exactly. In the player's text they are called fire, water, earth and wind; never "temperature", "humidity", "fertility points".

### Fire

- A fire is a **thing at a place**: it has fuel, somebody who minds it, and a state: *out, embers, low, burning, fierce*.
- It **eats**: by its state, twice as much in a draft, a third when banked under ash for the night. Green wood gives half and smokes; charcoal gives double and hardly smokes; dung and reed are poor and always there.
- It **reaches**: little in the open, far in a closed room. A stone foot takes it in and gives it back for half a night. Light reaches too: work after dusk needs it.
- It **travels**: as a coal in a pot, as sparks on the wind into dry grass, thatch and wood stacks, and in a caller's hands.
- It **leaves behind** ash, charcoal and smoke.
- One sees it: glow of the windows, color and lean of the smoke (white: wet wood; thin and blue: well kept; none: out), snow missing from a roof, breath before people's mouths.

### Water

- Open water with a level; **damp** in every soil; snow and ice as water that waits. It runs downhill, seeps away fast in black rock and slowly in clay, and dries by sun and wind.
- It is **clean or foul**, and foulness runs with it: whoever tans or keeps animals upstream is drunk downstream.
- It takes: fire (wet wood, damp houses), soil (hard rain on a bare slope), stores (mold).
- One sees it: dark and pale soil, reflections, green edges where it seeps, a dull skin on foul water, drip lines, frost.

### Earth

- Soil has **depth** and **strength**. Crops take strength, each its own amount; beans, ash, dung, silt and rest give it back. Bare slopes lose depth to rain and wind, and for good.
- Stone carries, stores fire and cold, and shuts out wind. Loose ground gives way: heavy houses near a cut or on wet slopes crack.
- One sees it: dark crumbs or pale dust, what weeds grow, how high the crop stands, cracks in a foot of stone.

### Wind

- One wind for the valley, with a direction and a strength that change by the hour, and the **lee** of every slope, wood, wall and house.
- It dries (hay, fish, wood, clay, mud), draws (kilns, chimneys), turns mills, carries (seed, dust, sparks, stench, sickness) and takes the fire out of leaky walls.
- **Still air** is as bad as a storm: smoke and sickness stay where they are.
- One sees it: grass, smoke, washing, snow, leaves, a haze over the streets.

### The six pairs

The unions of the old game keep their names and pictures and become what they are in truth:

| Pair | It helps | It harms |
|---|---|---|
| **Steam** (fire, water) | boiled water is clean; baths heal; steam loosens the lung | wet fuel, scalds, dripping walls |
| **Emberstone** (fire, earth) | stone foot, kiln, brick, tile; ash makes soil | clay and lime eat whole woods |
| **Spark** (fire, wind) | draft for steel and glass; smoking and drying for winter | double hunger of every fire; the loose fire |
| **Bounty** (water, earth) | fields, clay, silt after the flood | mud on paths, slides, rot in the root cellar |
| **Mist** (water, wind) | fog nets drink water out of the air; snow cover saves the seed | frost in blossom, cough, damp stores |
| **Echo** (earth, wind) | cool dry cellars with a draft; the iron that is heard in time | dust, soil blown away, cold through every crack |

### Every trouble has more than one answer, and every answer costs another element

| Trouble | One sees it coming by | Answers |
|---|---|---|
| **Cold** | calendar, wind turns, thin piles | more fuel (wood) · fewer hearths and people closer together (sickness) · walls and lee (work, stone) · stone feet (clay, fuel) · work in summer, sleep in winter (time) |
| **Hunger** | the Tally, pale fields, longer oven line | more field (soil gets tired) · beans and ash (less grain this year) · smoke, dry, salt (fuel, days of sun) · forage and fish (people far away) · thin rations (weak people) · fewer mouths (nobody says that aloud) |
| **Thirst** | cistern marks, stream shrinks | cisterns for snow · fog nets · channel · carry it (hours) |
| **Foul water** | dull skin, bellies | boil it (fuel) · move the dirt below · a longer channel |
| **Smoke and damp lungs** | haze over the street, cough at night | charcoal · wood cut a season ahead · chimneys apart · a gap for the wind (cold) |
| **Loose fire** | dry grass, wind, unminded hearths | the Watch (tired people) · gaps between houses (longer ways) · stone and tile · water at hand · the Watch Iron |
| **Snow** | leaning roofs | steep roofs · shovel · fire under the roof |
| **Tired soil** | pale dust, thistles | rest · beans · ash and dung (that is fuel too) · new terraces (stone, years) |
| **Flood and slide** | the thaw, bare slopes, cracks | trees left standing above · drains · not building there |
| **Rot** | smell, flies, rats | cool cellar · draft · eat it now · salt and smoke |
| **Fever** | winter guests, crowding, still air, foul water | space · boiled water · bath · keep the sick apart · a healer who has not caught it yet |

### Calling: moves, never makes

Calling is no way around the elements, it is the most exact tool for them. **What comes here is missing there**, and it takes strength from the body of whoever calls.

- **Fire** is taken from a burning fire. It keeps one bed from freezing, dries one stack, steers a loose fire away from a roof; the hearth it came from is weaker or out. By day it comes easily, on the longest night hardly at all. An Ember caller says aloud from where: "From mine." To take from another's hearth without a word is the worst thing one can do here.
- **Water** comes from a source one can point at, and lowers it. At full moon it comes twice as willingly. It puts out a fire at the price of tomorrow's drinking.
- **Stone** that walks leaves a hole, and loose ground where it stood.
- **Wind** called into a kiln street leaves the next one in smoke.
- Calling makes hungry: whoever has called for a day eats for two. A tired caller calls worse, falls ill sooner, and can die of a night too many. At first there are two or three among two dozen (among the Windfolk every third), and what the others think of them is in `docs/CULTURES.md`.

The Keeper's own callings (twelve, from `calm-1`) follow the same rules: every one names its source, and the ghost shows what it will cost and where.

## People

Every person is somebody, and can be followed from birth to ash.

- **Body**: fed, watered, rested, in reach of a fire; strength; lung, belly, wounds, fever. Weakness comes before death by days, and is visible: slow, stooped, sitting down.
- **Age** in words, never in numbers: new one, child, young, grown, old. A life lasts some twenty years of the valley. Children fetch kindling and learn by standing next to somebody; the old work little and teach much.
- **Skill** by doing, faster beside a master. Tools count, and wear.
- **Kin and friends**: parents, children, coal-kin, somebody one cannot stand. Families like to live together and eat at the same oven. Whoever loses somebody works badly for some days, and should be left alone.
- **Nature**: one or two traits that matter (sleeps lightly: good for the Watch; proud: does not report hunger; sweet tooth).
- **Death** has a cause and a cause behind it, and the town remembers name, day and reason. It is told quietly: a bed, a fire, a name. No blood, nothing on display. Food goes to children first unless you order otherwise.
- **Leaving**: whoever has lost trust packs, says goodbye to friends, and goes; the boat back runs from thaw to late autumn.

**Trust** (0 to 100) is the memory of the town: rations kept, dead burned as is proper, promises, watches shared fairly, a warm bed. It rises slowly and falls fast. Low trust: food is hidden, watches are skipped, somebody goes.

## Work and things

- **A thing is somewhere.** Every sack lies in a yard, a building, or on a back. Somebody carries it. Ways cost hours, and therefore the town has a shape. Paths make faster, mud and snow slower.
- **Yards are drawn**: a field, a wood to be cut or spared, a storage yard, a drying yard, a burial ground. Any size, any shape, following the ground. Houses and workshops stay whole buildings with their own face, and work spills out into the yard next to them.
- **Posts and order.** Every place has posts; one gives hands to it, says what is urgent, and people find the rest themselves by nearness, skill and need. Whoever is not needed at a post carries, gathers and repairs. In danger one sound calls everybody to one thing: the **Watch Iron** of the Emberfolk, a hanging iron plate that is struck; the drum, the hauling song, the bells of the others.
- **Things go bad, wear out, get wet, burn.** Every food has its time, raw, smoked, dried, in the cellar, in the frost.
- **The bench stays** (22 techniques, 113 compounds, 44 blueprints) and gets a reason: a better oven spade, a lung tea, a lamp that does not spark, a winter soup that keeps. What the Keeper finds there, a workplace can make from then on. Pieces are used and wear out.
- **Buildings wear**, faster in frost, damp and smoke. Repair is a post.

## The year

20 days, five to a season; a day is six minutes at 1x; pause, 1x, 2x, 4x, 8x. Everything can be ordered while the game is paused.

| | The land | What has to be done |
|---|---|---|
| **Spring** 1-5 | meltwater, flood in the hollows, hungry days before the first green | sow barley and beans, fill the cisterns, mend, forage |
| **Summer** 6-10 | dry, stream shrinks, fires go for a walk | cut wood so that it dries, build, dig, fish, watch the grass |
| **Autumn** 11-15 | harvest, first frosts, the **Tally** (day 13) | harvest, smoke, dry, move closer, repair roofs |
| **Winter** 16-20 | frost, wind from the pass, short days; Ember Night on day 18 (days by the customs of the Emberfolk; each people has its own, full moon is on 4, 9, 14 and 19) | keep fires, share, heal, craft, wait |

No year is like the other: a dry summer, an early frost, a still winter, a wet harvest. The signs come one or two days before.

## No fog about why

Players of such games mostly die once without knowing why, and stop. So:

- **Every number answers "why?"**: a click shows what makes it, largest first, each part with the place it comes from. Every death, every failed harvest, every cold house has its chain: "Rensa died of cold. Their fire went out in the night. Nobody had the watch. All watchers were cutting wood."
- **The Tally** any time: with what lies there, with these rations and hearths, the wood lasts for so many nights and the food for so many days, and winter for so many more. An honest guess, drawn as a line, wrong only where weather is. (Tidefolk have none; they find counting indecent. There one reads the heaps.)
- **One warning, early, once**, with its place and two answers that would help. Never a heap of red signs.
- **The land comes first**: the game can be played with all panels closed by whoever looks closely.

## Calm

It stays a beautiful, quiet game about something serious. No timers, no attacks out of nothing, no punishment for thinking. The pause is free, evenings are long, music goes on. Threats are slow and can be seen. Nobody laughs at the player, and nothing is staged to make them cry.

**Gentle**: nobody dies of hunger or cold; people fall ill, work less, leave. **Honest**: as written here. **Harsh**: worse weather, thinner soil, no warnings.

**A town can end.** Then the valley stays as it is: empty houses, terraces, cisterns, beds with name stones. One may let the next boat come, into the same valley, years later, also with another people. The new ones find walls, deep soil where somebody's grandparents lie, and a cold oven. Nothing was for nothing.

## Phases

1. **First Winter.** The Emberfolk, 24 to about 100, in any valley: everything above for fire and the people of fire, first complete year, repeatable.
2. **The Town.** To about 400: herds, healers and epidemics, knowledge that lives in people and can die, masters and pupils, customs with real choices, trade by boat with prices that depend on others' winters, the bench in full.
3. **The others.** Stone, then Tide, then Wind: first each as a beginning of its own (`docs/BEGINNINGS.md`), then as neighbors who come when their element does well in the valley and the player agrees; living together; mixed houses, common finds.
4. **The outside.** What comes over the pass: refugees, toll, robbers, neighbors in need. Whether there is fighting at all is the user's decision, later.

## Phase 1 in detail

**Start.** Dawn of the first day of spring, foot of the Ember Terraces beside the stream. 24 people in 7 families, among them Orukan (old, glassblower, knows the colors of fire), two or three callers, five children, three old ones. One coal in a clay pot. Food for 6 days, 30 loads of wood, tools for 12, seed for one field.

**What there is to build** (existing models reused; *new* ones ordered): Hearth (first fire and heart of the town: the Common Hearth), Ember House, Court House, *Oven House*, *Wood Yard*, *Smoke Loft*, *Cistern*, *Fog Net*, *Sick Room*, *Watch Iron*, Storehouse, Charcoal Kiln, Smithy, Glassblower, Tea Roaster, Teahouse, Workshop, Lantern Post; and drawn: field, wood, storage yard, drying yard, burial ground (terrace beds with name stones), path. No bond opens them: what they cost is what holds one back.

**Crops**: barley (much food, tires the soil), black beans (less, gives back), warm-ground roots (only near the vent, also in winter, few), ember pepper and tea (no food; trust and trade). **Gathered**: herbs, berries, mushrooms, eggs, fish from stream and lake. **Fuel**: green wood, dry wood, charcoal, brushwood.

**Customs in phase 1**, each with a price on both sides: rations (full, lean, thin), gray bread, and who eats first · how many hearths burn at night (every house, every second one, all in the Common Hearth) · how long the Watch is · whether the dead get their fire in winter or wait for spring (their family's grief waits too). And without a button: it keeps, spark's leap, coal-kin, ash side and flame side, hollow stacks, help after dark, Ember Night.

**It is done when** the following holds, measured by the core's test players on 20 seeds at Honest:

| Test player | must |
|---|---|
| Idle: gives no order after the first morning | lose the town before the thaw in 18 of 20 |
| Careless: builds, never looks at the Tally | lose 4 to 14 of 24, town lives in 14 of 20 |
| Careful: follows the calendar above | lose at most 2, in 18 of 20 |
| Careful, on Gentle | lose nobody |
| Newcomer: does only what the advice line says | keep 20 of 24 or more in 16 of 20 |

- Every death has a chain of at least two causes, and at least one of them was in the player's hands.
- Fire, water and earth each stand behind at least one in ten of all troubles, the wind behind one in twenty (measured: houses close together keep most of it off, and a number raised for its own sake would be a lie); none behind more than half.
- For every trouble of the table at least two answers work, shown by a test each.
- 400 people: mean tick under 1 ms, worst under 4 ms on the laptop; no jump when a day or season begins.
- Somebody who has never seen the game understands within ten minutes that winter is the problem, and within one hour why their first death happened.
