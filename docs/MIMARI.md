# How the four peoples build, and how the world is painted

The authority for every order of a picture and for every material. Two rules hold it together:

1. **Four shapes.** A people is not a colour on the same cottage. Land and weather give a material, the material a way to build, and that ONE basic shape. Painted black, at 90 pixels, a stranger sorts all buildings into four heaps without a mistake.
2. **One world.** It is a mythical ancient Asia, painted by hand: dignified, crafted, misty, a little melancholy. Not a toy, not a fairy-tale cottage, not science fiction, not a desert or a Mediterranean village.

We take the method from real building traditions of East, Inner and South-East Asia and the polar coasts. Never a building, city plan, emblem, animal, costume or name of a known film, series or game; never name one in an order. If something looks like a known place, it is painted again.

## Four shapes

| | Kor: triangle ▲ | Akar: half circle ◠ | Balkaya: square ■ | Esin: line and disc ⟟ |
|---|---|---|---|---|
| Tradition | castle keeps and steep halls of volcanic islands | ice houses, canals and stairs of the polar coasts, built with the skill of East Asian masters | walled courts, earth fortresses, cave rooms of the loess highlands | cliff-hanging mountain halls, covered bridges, wind-catchers |
| Mass | slim, steep; height 1.3 to 2 x width | low, round, wide; 0.5 to 0.8 x width | broad, heavy; 0.35 to 0.7 x width | slender, open; 1.6 to 2.5 x width |
| What rules | the ROOF, two thirds of the height | the ROUND WALL and the water around it | the WALL, two thirds of the height | the AIR between the parts |
| Foot | high foot of fitted black stone, walls leaning inwards, steep stair | round steps in a basin of turquoise water with a white stone rim | big grey stones, broad stair | posts or columns on pale rock with grass; one sees through beneath |
| Wall | black lacquer, dark red posts, brackets | curved slabs of pale blue ice, frozen overnight in the round salt pans and lapped over each other, on a rim of white stone | yellow-ochre rammed earth with VISIBLE layers and stone courses (large smooth walls tear in 3D) | mostly missing: slender arcades, honey-wood railings |
| Roof | very steep, crimson, straight edges running out into long points, ridge ends like two flames of dull gold; bigger halls: several gables behind each other | low dome in two or three layers (each one ring of slabs; the finished models with layered domes are right as they are), each with a soft projecting rim like lapping waves, thick snow, short carved pendants | low, very wide, jade-green glazed tiles, straight edges, heavy square ridge ends, ONE layer; or flat with a garden; or none, cut into rock | thin wide round roofs like opened parasols, saffron and cream, several on one stem with much air between; or a taut triangular sail |
| Openings | gable of black lattice, glowing; slits | round moon gate, round lattice windows | deep square gate, few small square windows | tall arches, big moon openings, sky behind |
| Accent | copper chimney mouths, plain dark red banners | indigo hangings edged with thick twisted hemp rope, grey-brown and dull (never white fur; honey-coloured rope is taken for a lamp and glows), ribs of a whale | persimmon, ginkgo, moss, big jars | small bronze bells, saffron streamers |
| Palette | charcoal, crimson, dull gold | white, glacier blue, indigo, silver | ochre, jade, warm grey | chalk white, saffron, honey, a little turquoise |
| Never | wide low roofs, green | timber house, tiles, gable, red, plain bubble dome | steep or many-tiered roof, round house, battlements, beam ends | blue roof, pointed spire, dome, concrete mushroom |

## Why it is built so

Each people builds one thought (`docs/ROOTS.md`). An order that cannot say which one is not painted.

- **Ember**, *master it, or it eats you*: a house is a furnace one lives in. The black foot takes in the heat and gives it back at night, everything narrows to the one point where the smoke leaves, and on the way it cures fish. One straight line leads from the gate up to the fire; left is like right, because every fault is meant to show. Dark inside, so that one sees the fire. Two gables around a brazier (ev2) are two households with one fire: coal-kin.
- **Tide**, *nothing stands still, and nobody is alone*: round, because a corner is a place where somebody sits alone. The middle is water and belongs to all; the light comes from below and moves. The roof is lent by the winter and goes back in spring. A house leans on the next one, and the last on the first.
- **Stone**, *what lasts is what was done properly*: first the wall, then the house. Layers are generations, the lowest the oldest, and nothing is ever pulled down. Closed to the street, open to the court; low doors, so that everybody bows; the best room is the storeroom.
- **Wind**, *hold on to nothing*: only what one needs to arrive and to leave. Posts, a roof the shape of a hat, a landing on every side, an empty middle, everything hung. What is missing is the building.

**Wind stands nearest to the limit** (people: `docs/LOOKS.md`). *Always there*: thin wide round parasol roofs with air between them, posts one can see through, bronze bells under the eaves, long cloths, a landing; in the sky the flat ray. *Never together*: needles of rock in the clouds and pointed spires or closed white towers; a round court and rows of statues or of people in the same robe; a high gate and an animal lying in front of it.

**What contradicts it in the finished models** (judged by the ordered pictures `art/raw/<id>.png`; the meshes were not opened one by one), and the smallest mending:

| Model | Contradiction | Mending |
|---|---|---|
| esin_ev1, esin_ev2 | one stair, no landing on the other sides | three short planks as an instanced part; rays and people arrive there |
| akar_tekne, akar_dokuma, akar_tuz, akar_golet, akar_canlar | still a **square basin**: four corners. The others are mended (`basin` in `tools/mend.py`): the pool follows the round foot of the house, with a ring of white stones | long buildings with straight sides: the outline has to be drawn by hand, or a new picture |
| akar_ev1 | stands **alone** | an instanced bridge as soon as a neighbor is within six tiles; without one a bare mooring post, which is what loneliness looks like here |
| Tide lamps | light from posts, not from below | small floating lamps in the basins at night; the rib lamp only at landings |
| kaya_ev1 | a closed box without court or air shaft | a small square shaft with a thread on the roof; the court appears between houses that touch |
| all Stone houses | no row of stones by the door | one instanced row of five, fist to barrel |
| kor_direk, kor_fener | a fire burns with nobody near | lit by the watcher on the round, dark after midnight where there is no watch |

Fits as it is: the doors of esin_ev2, esin_ucurtma and esin_kitaplik and all openings of esin_konak (no leaf, no pane, one lamp in each), the gates of kaya_ev2 and kaya_konak (1.2 m clear under a second stone, always closed; that of kaya_ev1 was low already), kor_ev1 and kor_ev2 (mended by `tools/mend.py`: only the gables glow, no chimney, the smoke rises between the horns), kor_konak, kor_kule, akar_ev2, akar_havuz, akar_tekne (but for the square basin), kaya_konak, kaya_asevi, esin_ev1 (but for the landings), esin_canci.

Lamps are the same warm amber #FFC24A in all four (finish.py and the night find them by it): one fire, four kinds of windows.

## How it is painted

The four pictures `art/raw/target-<folk>.png` are the goal, for buildings and for the game itself:

- Watercolour and gouache on paper: washes that vary inside one surface, grain of the paper, no gloss, no plastic, no speckled noise.
- Restrained natural colours, one strong colour for each people. Grass is a greyed olive, never lime; stone is warm grey.
- Clear, calm shadow shapes in two soft steps; shade is a cool violet-grey wash, never black. Fine darker contours in the colour of the thing itself, never a black outline.
- Depth by mist, as in an ink landscape: every ridge further away is paler and flatter, mist lies between them; the sky is a wash.
- Believable proportions: doors a person high, joinery one can follow (post, bracket, beam), real thickness.

## Writing an order

- Shared paragraph: as in `art/orders/kor_ev1.txt`. It names the world, the painting and what 3D needs; the folk's part names material and "Never". The roof is described anew for every building: the same sentence in every order makes twins.
- Reference: only `art/raw/target-<folk>.png`. Seen from above the whole thing, foot included, fits exactly into its <w> to <d> rectangle.
- Name no film, series, game or studio, and no kind of them either ("like an animated series"): the painter then paints that one. Say brush, paper, scroll, material.
- How people look and what they wear: `docs/LOOKS.md`, what a garment means: `docs/CULTURES.md`. Always ours: the sign of the Tidefolk is the shell; nobody has a shaved head with a sign on it, or a sign on the skin at all; the cloud ray is a smooth, flat ray, without legs, wool or a mark. On the houses of the Tidefolk the edge of the indigo cloth is rope (from above a pale border reads as fur).
- What breaks in 3D: thin ropes, single leaves, cloth as thin as cloth, large walls without layers or blocks. Railings, lattices and columns hold when they are few and thick.
- Each building has another plan, another height and its own big thing one sees first. Before the 3D queue: `python3 tools/siluet.py`; what could be another folk's or its neighbour's twin is painted again.

## What one sees first

**Kor.** ev1: one steep gable on a black foot. ev2: two gables of unequal height around a brazier court. konak: three gables behind each other, growing like a fire. komur: a black pointed kiln cone with a glowing foot. demirci: three tapering chimneys over an open forge. camci: an open hall around the round furnace. lak: a long narrow hall, red dishes drying up the whole gable. fener: a slim tower that is itself a lantern. kavurma: a huge copper pan under a pointed smoke hood on four posts, no house. cayevi: a terrace on tall red posts over the slope with a view. kaplica: steaming pools stepping down black rock. kule: the slim keep of black stone with an open fire bowl on top. direk: stone post with a small steep lantern. kapi: two leaning red posts with one steep narrow roof.

**Akar.** ev1: round hall with a moon gate, dome in two layers. ev2: two such halls, one high, one low, sharing a landing step. konak: a wide hall with three layers behind five whale ribs, water falling down round steps. balikci: half round open hall, drying fish, a boat. tekne: open half barrel with a hull and a slipway. dokuma: a curved arcade with long indigo cloths. tuz: round white pans stepping down. sera: a clear ice dome with green inside. ilac: a small round house with a big round window of jars, a steaming bowl. canlar: a great standing ring of ice-stone with shell bells. buzhane: a round kiosk with a counter all around. havuz: a round pool in front of an open scallop shell of ice, a pearl in the middle. direk: rib with a lamp. kemer: two ribs meeting.

**Balkaya.** ev1: a square walled house with a low wide jade roof. ev2: two storeys of stepped terraces, a roof only on the top one, a garden on the lower. konak: a great square wall under one ring of jade roof around a court with a ginkgo. comlek: a climbing kiln of square chambers and a low shed. asevi: a wide open front under the widest roof, giant pot inside. davul: a square stone terrace with the great drum in a square frame, no roof. orman: a low house dug in under a young wood. tas: a cut rock face with a square crane. maden: a stone door frame in the rock, jade, a cart. cay: square tea terraces with a small walled hut. direk: a mossy square stone lamp. Teras, kup, bahce, tas_halka stay.

**Esin.** ev1: a round wooden room high on posts under one parasol roof. ev2: three rooms at different heights around one stem, each with its own roof. konak: two slender towers with parasol roofs, joined by a long covered bridge. degirmen: an open tower on legs for the sail wheel. ucurtma: a terrace on long posts, a tilted sail, kites below. kagit: racks of drying sheets under a long thin roof on posts. keci: a round fold with one small parasol. tutsu: an open round pavilion, spirals of incense hanging in its arches. canci: a tall frame with bells one above the other. kitaplik: an open round shelf tower with four thin roofs. org: a fan of tall upright pipes behind a small stage. yel_kapisi: a tall moon ring on a needle of rock between two sails. direk: mast with streamers. Cark, cicek stay.
