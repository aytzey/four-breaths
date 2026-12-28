# Four beginnings: choosing a people and a valley

The user's decision of 27 December 2026: at the start one chooses **the people** and **the seed of the map**. A town still begins with one people, and the others can come later; but which one is first is up to the player. So each of the four has to carry a whole game alone, and it has to be **another game**, not another coat of paint. The rules of the elements are the same for all (`docs/WINTER.md`); what differs is written here and in `docs/CULTURES.md`.

Built one after the other: Emberfolk first, then Stonefolk, Tidefolk, Windfolk. A people that is not finished is not offered.

## The start, two pages

**1. Who?** Four tall painted pictures side by side, the people at work in their weather. One sentence each, below it what their land has too much of and what it lacks, and how hard the first winter is. Nothing else. (Texts, and which people is ready: `data/start.json`.)

**2. Where?** The valley as a painted map on one sheet of paper, seen from above at an angle. A die rolls another one. The seed stands below as a **word** and can be typed over: any word or number is a valley, the same one for everybody. On the map three landing places in the land of the chosen people, each with one line of truth ("Water at the door, wood half a day away"). Small, in the corner: Gentle, Honest, Harsh. **Begin.**

## What a seed changes

Today every seed is the same valley with other bushes. From now on it is another valley:

- **Plan**: where fire mountain, bay, canyon and cliffs lie, how the river runs between them, where it can be forded; one, two or three arms of the bay; a wide meadow or a narrow pass in the middle.
- **Ground**: how deep the soil is and where, warm ground and vents, springs, clay, copper and iron, old woods and bare slopes.
- **Weather**: which wind rules, how much snow, whether summers are dry. A valley has a character of its own that one gets to know over the years.
- **What was there before**: an old terrace, a broken cistern, a grove with names nobody knows.

Always true, tested over 200 seeds: every people has its land with three landing places that can be survived; every land can be reached on foot from every other; the river ends in the bay; no place is without a second way out; two valleys with different seeds are told apart at first glance on the map.

## One sack of grain, four towns

The plainest test of whether the four are different: a sack of barley is brought in at noon. What happens to it?

- **Ember**: it goes to the common store and is written down. Every oven gets its part by the ration that was fixed at the Tally. What a house saves lies by its door, where all can see it.
- **Tide**: it is divided on the spot, before anybody speaks, by crews. By evening there is no sack any more, and no store either. Whoever wants to save it for winter has to win that argument at low tide, while the water rises.
- **Stone**: it goes into the jar of the family whose field it came from. Whoever has nothing sits down at that family's table and eats, and nobody mentions it. In spring all families together open the oldest jar.
- **Wind**: it is weighed, and half of it goes on with whoever leaves tomorrow, because over there it is worth salt and medicine. The other half hangs on lines, in bags one person can carry.

## What each element is to each people

| | Fire | Water | Earth | Wind |
|---|---|---|---|---|
| **Ember** | what one sits up for | used three times | made of grandparents | an enemy at the wall, a helper at the kiln |
| **Tide** | a guest who has to stay outside and sends in hot stones | the road, the field, the clock; and what one can drink comes from far up | what gets into the shoes | what one asks before going out |
| **Stone** | dear: one fire, seven baskets, one warm wall for four rooms | must be led, or it takes the slope along | the inheritance | what the shaft lets in and the wall keeps out |
| **Wind** | carried along in a pot, burns heather and goat dung | is caught in a sail, or fetched far below | too heavy | the neighbor |

## How they are built into the rules

One code, `data/peoples.json` with one entry for each, and a handful of rules only one of them has.

| | Ember | Tide | Stone | Wind |
|---|---|---|---|---|
| **Who lives together** | a hearth: 3 to 6, tied to others by coal | a **crew** of nine in one boat, children in the bow and old ones in the stern | a **court**: four generations, 12 to 20 | whoever is there: 2 to 5 to a house that belongs to nobody; one in three is away |
| **Who owns** | the town; the house its pile | nobody; shares | the family; the table is open | what one can lift; gifts wander |
| **How an order works** | at once; but rations are a promise from the Tally until spring, and to change them costs trust, the second time in a season double | from the next low tide on; a shell with the dark side out means it will not be done | after 1 to 3 evenings at the table, then fixed until harvest, unless somebody says "Actually" | at once, but it needs somebody who knows the way; if they leave, the others stand around |
| **When they work** | from sunrise practice to dusk; the masters after dark; watch at night | with the tide, an hour later every day: at high water all work, at low water all talk | by the seven baskets, long and steady | when the wind blows; on a still day mills, wings and roads rest |
| **How the town looks** | rows along the slope, a spark's leap of gravel between houses, one oven for each quarter | closed rings of houses around basins, one shore fire each, stairs and canals up the slope | wall to wall around courts, half of it inside the slope; squares with a gate and one odd law each | a chain along the ridge, each house in sight of the next, tents below the flock |
| **Why it looks so** | sparks do not jump gravel; a short way to the oven | a boat at the door saves the hauling; no house of ice bears a fire inside | shared walls keep a fire three times as long | only an unbroken chain passes on news, and the way home |
| **What they eat** | ash bread, beans, roots, smoked fish | fish, seaweed, sauce, bought grain | rice, dumplings, pickle, persimmon, all steamed | barley meal, cheese, dried fruit, honey; no meat |
| **What they burn** | wood, charcoal, the ground itself | driftwood, little of it, on the shore | straw, husks, dung, prunings | heather, goat dung |
| **What kills them first** | the empty wood pile | the days without a catch | the slope, and still air | the white days without a store |
| **What saves them** | counting in autumn | everything on one evening | what grandfather dug | having somebody somewhere else |

## The first year of each

**Emberfolk: the year of the wood pile.** Written out in `docs/SURVIVAL.md`. 24 people, one coal. Question of the year: *how many fires can we afford?*

**Stonefolk: the year of the slope.** 28 people, two families who have not spoken to each other since the journey. Loess canyon, a stream that comes only in spring and after storms. They carry a jar of brine, rice seed and a sapling. (Rice stands only where a rim of clay has kept the spring flood; the first year mostly means beans.) In spring one digs in: every room is quick and cheap, and takes strength from the slope the terraces shall stand on. Summer: lead the water, or lose it. Autumn: the harvest is large, if the drains hold. Winter is mild inside, and then the air is used up: smoke, cough, fever, and the choice between a cold shaft and a sick child. Because orders are fixed at the long table, one plays a season ahead. Two or three callers can lift a wall in a day, if one can bear what it leaves behind. Question of the year: *what do we take from the ground that our grandchildren will miss?*

**Tidefolk: the year of the full and the empty beach.** 27 people, three crews, three boats. The bay gives an enormous catch four or five times a year, for one evening, mostly at full moon, and then for days next to nothing. Salt needs sun or fuel, and there is neither to spare. In autumn the salt pans are needed for the roofs of ice, just when the last shoal comes and wants salting. In winter the ice carries and one fishes through it, as long as it holds. There is no store, only shares, until the player has convinced the meeting of one. Question of the year: *what do we keep, we who keep nothing?*

**Windfolk: the year of the roads.** 20 people, six of them always away. The cliffs feed nobody: goats, a little barley, honey, berries. Below the needles grazes the flock, and wherever it goes this season one is there in an hour. What they have is ways: each journey is planned like a piece of work (who, where to, with what, back when), brings salt, grain, wood, seeds, news, and sometimes fever. Before winter the town decides whether to stay up, tied to its posts with half the food, or to go down to the lee with everything one can carry, to another camp that must have been made ready in summer. Whoever is still on the road when the white days come needs every bell of the line. Question of the year: *who do we send, and who do we wait for?*

## Rites: how a culture is seen, paid and remembered

A rite is a small play in the town with real people, and it does something. All have the same form in `data/rites.json`: *what sets it off · where · who comes · what they do, step by step · what it takes (hours, things, strength) · what it gives (trust, grief eased, kin, skill passed on) · what happens when it is refused or cut short.* The Keeper may always say "not now", and pays for it.

| Occasion | Ember | Tide | Stone | Wind |
|---|---|---|---|---|
| **A child is born** | whoever had the watch that night names it in the morning, and brings a stick a day until spring | the crew calls names over the water until it turns its head at one | a sapling is planted, the great-grandfather holds the spade and gives advice | the name goes along the line from house to house and back; what comes back is the name |
| **Somebody learns** | the candle walk; then a winter of watching without touching; the first glass always goes to the teacher, who drops it | a season in every boat but the parents' | a lump of clay that has to be kept moist until the teacher has forgotten why | is sent off with a letter that says "keep them busy" |
| **Two marry** | two coals in one pot | two boats lashed together for a season | two brines poured together, a week of worry | two kites on one line |
| **A decision** | the Tally: three who cannot stand each other, aloud | on the wet sand, until the ankles are wet | the long table, until there is only pickle | whoever knows the way says it while walking |
| **Somebody dies** | the fire, then the terrace bed | one mesh of the net | the young fruit tree | from house to house along the line; the bell by the path |
| **A stranger comes** | lays a stick on the fire | gets a share, and a question | "There's room." | is asked for news before the pack is off |
| **A quarrel ends** | one flame between two palms: whoever has to breathe in has lost, and is served first | one goes into the water, coat and all, and the other has to go after | they eat from one bowl until it is empty | both leave, and come back with a present |
| **The feast** | Ember Night, every fire in one ring | the Thaw, everybody afloat | the Harvest Drum | Kite Day |

And small ones that need no occasion: the watch song; the stone that is dropped at the door, and the bigger one that is lifted in passing; dividing before talking; the jump with the pack. They run all day without a word of explanation. Whoever watches a street for a minute knows who lives there.

## How it is proven that the four are different

- With labels off, somebody who has never seen the game sorts twelve pictures of a street at work into four heaps, by what people do and not only by the roofs.
- The same careful test player with Ember habits loses a Tide, Stone and Wind town. Each people needs its own.
- For each people the first cause of death over 20 seeds is another one.
- Each custom of `docs/CULTURES.md` can be switched off in a test, and the town then does worse at one thing and better at another: no custom is only good.

## The two files

Drafts for the core; keys and ids are fixed, numbers are a start. Things are ids of `data/goods.json`; those that do not exist there yet stand with their names in `peoples.json` under `new_goods`. The texts of the start page and whether a people is offered are in `data/start.json` and nowhere else.

**`data/peoples.json`**: `peoples`, one entry each.

- `start`: who and what lands. `callers` from-to; `away` how many are on the road; `food` in days for all of them, `of` its shares; `fuel` in loads; `seed` in tiles; `tools` for how many; `lit` fires brought along; `with` elders by id; `not_speaking` two households at odds.
- `household`: `unit` what it is called, `min` and `max` people, `tie` what makes two of them kin.
- `owns`: who holds food, fuel and things (`town, share, crew, court, house, person, wander`).
- `order`: `from` when it begins (`now, low_water, table, now_if_led`), `delay` in evenings, least and most, `until` when it may be changed freely, `undo` the trust it costs before, `no` the sign of an order that will not be done. `promise`: what binds longer than the rest.
- `clock`: `by` what the working day follows (`sun, tide, baskets, wind`); hours, or the state of water or wind.
- `fire`: `inside` or on the shore, `burns` against an Ember house, `serves` how many houses (Stone: rooms), `smoke`.
- `foods`, `never`, `cooks` (who shares a pot), `fuels`.
- `callers`: `share` of the grown, `best` when a calling is easiest, `less` when it is hardest.
- `rules`: one entry for each line of the people's table in `docs/CULTURES.md`, in the same order, with its numbers. Each can be switched off in a test.

**`data/rites.json`**: 32 rites, eight for each people. `on` what sets it off (`birth, first_piece, comes_of_age, wedding, decision, death, arrival, quarrel, day:13, feast:<key of festivals.json>`); `needs`: what must be there, or it waits. `where`, `who`. `steps` in order: `by` whom, `do` (the words of `Do` in `Core/Life.h`, small letters), `h` hours, `see` for whoever draws it, `what` and `n` a good, `after_days` when it is not on the same day. `takes`: `h` hours for each who comes, `goods`, sometimes `days`. `gives`: `trust`, `grief` the part of it that goes, `kin` the tie, `skill`, `mood`, and what only this rite does. `refused`: the Keeper said "not now"; `cut`: broken off by an alarm; `waits` until when it is asked again. Texts `begin`, `end`, `no`: `{ad}` is the one it is about, `{dost}` the other one; a list means one of them is drawn.
