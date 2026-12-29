// Beyond Earth - journeys: strange places on the map, flights with a crew and trouble, and far places beyond the colonies.
// Each is a short chain of pictures with two or three answers. Who goes decides what they are good at. Original code, MIT licence.
#include "be_int.h"
#include <stdio.h>
#include <string.h>

enum { RUIN = 1 << BE_TR_RUIN, WRECK = 1 << BE_TR_WRECK, LIGHT = 1 << BE_TR_LIGHT, MOON = 1 << BE_TR_MOON, MARS = 1 << BE_TR_MARS,
       ROCKS = 1 << BE_TR_ROCKS, ICE = 1 << BE_TR_ICE, SILENT = 1 << BE_TR_SILENT,
       LAND = RUIN | WRECK | LIGHT, FLIGHT = MOON | MARS, FAR = ROCKS | ICE | SILENT, OUT = FLIGHT | FAR };
enum { ALL = 31, NO_DRAGON = 31 & ~(1 << BE_ERA_DRAGONS), DRAGON = 1 << BE_ERA_DRAGONS };
typedef enum { BOLD = 0, CAREFUL, CLEVER, KIND, STRONG, WAYS } way_t;
typedef enum { W_NONE = 0, W_GOLD, W_SCI, W_METAL, W_FOOD, W_FUEL, W_SKILL, W_SECRET, W_FAME, W_MOOD, W_HEALTH, W_ARMY, W_SHIP, W_FRIENDS, W_BOX, W_ROCKET } win_t;
typedef enum { L_NONE = 0, L_HURT, L_DEADLY, L_GOLD, L_CARGO, L_LOST } lose_t;

typedef struct { const char *say; uint8_t way, odds, win, lose; const char *good, *bad; } ans_t;      // good, bad: what the next picture begins with
typedef struct { uint16_t where; uint8_t era, stage, pic; const char *text; ans_t a[3]; } scene_t;    // @ the traveller, # the city they left from

// words that an era replaces (stars, crew, rocket, fuel) are fine; no doors and rooms on the back of a dragon
static const scene_t k_scene[] = {
    /* the way there */
    { LAND, ALL, 0, BE_TP_CAMP, "In the morning the guide is gone, and the map too. Three paths lead on.", {
        { "Follow the old stones", CLEVER, 62, W_NONE, L_HURT, "The stones were right.", "@ falls into a dry well." },
        { "Take the steep path", STRONG, 58, W_GOLD, L_HURT, "There are old coins on the path.", "Loose rocks. @ comes away limping." },
        { "Wait for shepherds", KIND, 76, W_FOOD, L_GOLD, "They share bread, and know the way.", "They know the way, for gold." } } },
    { LAND, ALL, 0, BE_TP_BRIDGE, "A rope bridge hangs over the gorge. Every second board is missing.", {
        { "Run across", BOLD, 56, W_SKILL, L_DEADLY, "One board breaks, behind @.", "The rope gives way." },
        { "Tie a rope and crawl", CAREFUL, 72, W_NONE, L_HURT, "It takes half a day, and it holds.", "The knot slips." },
        { "Climb down, and up again", STRONG, 60, W_METAL, L_HURT, "Down there lies good ore.", "The river is stronger than it looks." } } },
    { LAND, ALL, 0, BE_TP_BEAST, "Yellow eyes around the camp fire. They have followed @ for two days.", {
        { "Throw burning wood", BOLD, 60, W_NONE, L_HURT, "They run.", "Only half of them run." },
        { "Share the meat", KIND, 62, W_SKILL, L_HURT, "One of them stays, and walks along.", "They wanted more than the meat." },
        { "Sit still until dawn", CAREFUL, 70, W_NONE, L_GOLD, "Dawn comes, and they are gone.", "They are gone, and so are the bags." } } },
    { LAND, ALL, 0, BE_TP_STORM, "A storm takes the tent and half of the food. It does not look finished.", {
        { "Walk on through it", STRONG, 58, W_SKILL, L_HURT, "Two days won.", "@ walks in a circle for two days." },
        { "Dig in and wait", CAREFUL, 72, W_NONE, L_GOLD, "It passes over them.", "When it ends, the bags are gone." },
        { "Look for a cave", CLEVER, 60, W_SECRET, L_HURT, "In the cave somebody has painted @.", "The cave has an owner, with claws." } } },
    { LAND, ALL, 0, BE_TP_TENT, "Smoke, and strange tents. Others are looking for the same place.", {
        { "Share what we know", KIND, 64, W_SCI, L_GOLD, "They know more than we do.", "They take our notes, and leave." },
        { "Pass them at night", BOLD, 62, W_NONE, L_HURT, "Nobody wakes.", "Somebody wakes." },
        { "Join them as a cook", CLEVER, 60, W_GOLD, L_HURT, "They even pay for the soup.", "They did not like the soup." } } },
    /* the ruins */
    { RUIN, ALL, 1, BE_TP_DOOR, "A door of black stone, covered with carved hands. One of them fits @ exactly.", {
        { "Lay a hand on it", BOLD, 58, W_SECRET, L_HURT, "It opens, and somebody sighs.", "It is hot, and it holds on." },
        { "Read the signs first", CLEVER, 64, W_SCI, L_NONE, "It says: knock. They knock.", "It says something about soup." },
        { "Break the wall beside it", STRONG, 62, W_METAL, L_HURT, "There is bronze in the wall.", "The wall breaks on their side." } } },
    { RUIN, ALL, 1, BE_TP_CAVE, "Stairs go down into dark water. Far below something knocks, slowly, three times.", {
        { "Knock three times", KIND, 62, W_SECRET, L_HURT, "The water sinks away.", "The water rises." },
        { "Dive", BOLD, 54, W_GOLD, L_DEADLY, "@ comes up with a golden cup.", "@ stays down for too long." },
        { "Let the water out", CLEVER, 62, W_SCI, L_GOLD, "The old pumps still work.", "The flood takes the bags along." } } },
    { RUIN, ALL, 2, BE_TP_GEARS, "A hall of sleeping machines. One of them opens an eye and looks at @.", {
        { "Bow, and say hello", KIND, 62, W_SCI, L_HURT, "It bows too, and shows them around.", "It does not like guests." },
        { "Pull the large lever", BOLD, 54, W_METAL, L_DEADLY, "The whole wall opens.", "The floor opens." },
        { "Copy the signs, and go", CAREFUL, 74, W_SCI, L_NONE, "Forty pages of signs.", "The rain washes the pages clean." } } },
    { RUIN, ALL, 2, BE_TP_BOOK, "The last room is full of books. The roof has begun to fall.", {
        { "Carry out all they can", BOLD, 54, W_SCI, L_DEADLY, "Eleven books, and one burned sleeve.", "One book too many." },
        { "Take the one that lies open", CLEVER, 66, W_SECRET, L_HURT, "It has their own names in it.", "A cookbook, and a broken arm." },
        { "Hold the roof up", STRONG, 60, W_SCI, L_HURT, "@ holds it until all are out.", "Nobody can hold a roof." } } },
    /* the wreck */
    { WRECK, ALL, 1, BE_TP_WRECK, "It is larger than a town. One hatch is open, and there are fresh footprints. They only lead in.", {
        { "Follow the footprints", BOLD, 58, W_SECRET, L_HURT, "They end in the middle of a room.", "They end at a hole." },
        { "Knock, and call", KIND, 62, W_FOOD, L_NONE, "An old man brings them tea.", "Only an echo, a little too late." },
        { "Look for another way in", CAREFUL, 70, W_METAL, L_GOLD, "Through a hole full of good metal.", "Three days, for nothing." } } },
    { WRECK, ALL, 1, BE_TP_WRECK, "Half of it is under the sand. The wind plays on the other half like on a flute.", {
        { "Dig where it is deepest", STRONG, 60, W_METAL, L_HURT, "They dig out a wing.", "The sand comes back at night." },
        { "Follow the music", CLEVER, 60, W_SECRET, L_HURT, "It is not the wind that plays.", "It leads them over an edge." },
        { "Take what lies around", CAREFUL, 76, W_METAL, L_NONE, "Three carts full.", "Rust, and more rust." } } },
    { WRECK, ALL, 2, BE_TP_CAMP, "Deep inside somebody has lived for years. A bed, a lamp, the picture of a child.", {
        { "Look for a diary", CLEVER, 62, W_SECRET, L_NONE, "The last page is from last week.", "The mice have read it all." },
        { "Leave a gift, and wait", KIND, 62, W_FAME, L_GOLD, "In the evening somebody comes home.", "In the morning the bags are gone." },
        { "Take the lamp", BOLD, 60, W_GOLD, L_HURT, "It burns without oil.", "Somebody wants it back." } } },
    { WRECK, ALL, 2, BE_TP_GEARS, "The heart of the wreck still hums. It could light # for a hundred years, or burn it down.", {
        { "Pull it out by hand", STRONG, 54, W_METAL, L_DEADLY, "It goes on humming, in a sack.", "It stops humming. Then it screams." },
        { "Learn how it works", CLEVER, 60, W_SCI, L_HURT, "It is simpler than a mill.", "It bites." },
        { "Let it cool for a week", CAREFUL, 72, W_METAL, L_NONE, "Now it is only heavy.", "It never cools." } } },
    /* the light */
    { LIGHT, ALL, 1, BE_TP_LIGHT, "It stands between the trees, as high as a house. It gives no warmth and throws no shadow.", {
        { "Walk into it", BOLD, 56, W_SECRET, L_HURT, "It smells of bread in there.", "@ comes out a day older. Or ten." },
        { "Talk to it", KIND, 62, W_SKILL, L_NONE, "It blinks, as if it laughed.", "It listens politely." },
        { "Count how often it blinks", CLEVER, 64, W_SCI, L_NONE, "It counts, and waits for us to go on.", "@ falls asleep at nine hundred." } } },
    { LIGHT, ALL, 1, BE_TP_TREE, "The animals are not afraid here. A deer lies down beside @.", {
        { "Stay with it for a while", KIND, 68, W_SKILL, L_NONE, "It shows them where the light sleeps.", "It eats the map." },
        { "Follow its old tracks", CAREFUL, 68, W_NONE, L_HURT, "They end where the light begins.", "They end in a swamp." },
        { "We need the meat", STRONG, 60, W_FOOD, L_HURT, "They eat well, and say little.", "The deer was not alone." } } },
    { LIGHT, ALL, 2, BE_TP_LIGHT, "In the middle of the light an old friend of @ sits on a stone. The friend died long ago.", {
        { "Sit down and talk", KIND, 60, W_SECRET, L_HURT, "They talk until morning.", "It only looks like the friend." },
        { "Ask what it really is", CLEVER, 60, W_SCI, L_HURT, "It draws the answer in the sand.", "It does not like the question." },
        { "Step back, slowly", CAREFUL, 76, W_SKILL, L_NONE, "The friend waves goodbye.", "They will always wonder." } } },
    { LIGHT, ALL, 2, BE_TP_DOOR, "The light opens like a door. Behind it lies a summer that never was.", {
        { "Go through", BOLD, 52, W_SECRET, L_DEADLY, "It was only an hour, @ says.", "The door closes." },
        { "Throw a stone in", CLEVER, 66, W_SCI, L_NONE, "It falls up.", "The stone comes back." },
        { "Call into it", KIND, 62, W_FAME, L_HURT, "Somebody calls back: well done.", "Something calls back." } } },
    { LAND, ALL, 2, BE_TP_SWORDS, "Somebody has followed them. Five armed people want whatever is found here.", {
        { "Fight", STRONG, 54, W_FAME, L_DEADLY, "They will tell of this fight.", "Five are too many." },
        { "Offer them half", KIND, 68, W_NONE, L_GOLD, "Now they are ten, and friends.", "They take both halves." },
        { "Send them the wrong way", CLEVER, 60, W_GOLD, L_HURT, "They leave, and forget their purse.", "They come back, and are angry." } } },
    /* on a flight */
    { OUT, NO_DRAGON, 0, BE_TP_DECK, "Something hits us in the dark. A thin, cold whistle comes from below.", {
        { "Close it with bare hands", BOLD, 56, W_FAME, L_LOST, "The hands will heal.", "It breaks open." },
        { "Find the hole with smoke", CLEVER, 66, W_NONE, L_CARGO, "It is as small as a pea.", "Found, but half the stores are gone." },
        { "Shut that part for good", CAREFUL, 76, W_NONE, L_CARGO, "It holds. It will be narrow.", "Our food was in there." } } },
    { OUT, DRAGON, 0, BE_TP_STORM, "The dragon will not go on. It smells something in the cloud ahead.", {
        { "Fly straight in", BOLD, 56, W_FAME, L_LOST, "It was only thunder.", "It was not only thunder." },
        { "Trust the dragon", KIND, 70, W_SKILL, L_CARGO, "It finds a way around.", "The way around is long, and hungry." },
        { "Go in with a lamp", CLEVER, 62, W_SCI, L_CARGO, "Sleeping storm birds, hundreds.", "The wind takes the bags." } } },
    { OUT, ALL, 0, BE_TP_SWORDS, "Two of the crew have not spoken for a week. Today one of them drew a knife.", {
        { "Give them one task for two", BOLD, 58, W_SKILL, L_LOST, "In the evening they laugh.", "In the evening one is missing." },
        { "Hear both of them out", KIND, 68, W_NONE, L_CARGO, "It was about a sister.", "It was about the food, and it is gone." },
        { "Keep them apart", CAREFUL, 72, W_NONE, L_CARGO, "It is quiet again.", "They fight over the stores at night." } } },
    { OUT, ALL, 0, BE_TP_CAMP, "Food is missing. Behind the sacks @ finds a child who hid there before we left.", {
        { "Make them our cook", KIND, 70, W_FAME, L_CARGO, "Nobody has ever cooked better.", "They burn a month of food." },
        { "Teach them the stars", CLEVER, 66, W_SKILL, L_CARGO, "They find the way by themselves.", "They eat more than they learn." },
        { "Everybody gets less", CAREFUL, 72, W_NONE, L_LOST, "It is enough, just.", "It is not enough for all." } } },
    { OUT, ALL, 0, BE_TP_STORM, "A storm of light crosses our way. All the needles turn in circles.", {
        { "Hold the course", BOLD, 58, W_SKILL, L_LOST, "We come out on the other side.", "Not all of us come out." },
        { "Find the way by the stars", CLEVER, 66, W_SCI, L_CARGO, "Nobody ever had a map this good.", "The wrong star. It costs us weeks." },
        { "Wait until it is over", CAREFUL, 74, W_NONE, L_CARGO, "It was beautiful, too.", "It lasts, and we eat." } } },
    { OUT, ALL, 0, BE_TP_SILENT, "Somebody calls us from far away, in a very old language. It is not on our way.", {
        { "Turn towards it", BOLD, 56, W_SECRET, L_CARGO, "Nobody is there. But it knew us.", "Nobody is there, and we are late." },
        { "Answer, and go on", KIND, 68, W_FAME, L_NONE, "It says thank you, in our words.", "It stops." },
        { "Write it all down", CLEVER, 68, W_SCI, L_NONE, "It is a list of names.", "It is the same word, for hours." } } },
    { OUT, ALL, 0, BE_TP_DECK, "The water has gone bad. There is enough for half of us, or for half of the way.", {
        { "Boil it, drop by drop", CLEVER, 66, W_SKILL, L_CARGO, "It tastes of iron, but it is water.", "It costs all we have to burn." },
        { "Drink less, and sing more", KIND, 64, W_NONE, L_LOST, "Everybody lives, and sings badly.", "The songs become fewer." },
        { "Throw cargo out, go faster", BOLD, 64, W_NONE, L_CARGO, "We arrive with dry lips.", "Too much went out." } } },
    /* coming down */
    { FLIGHT, ALL, 1, BE_TP_LANDING, "The place we chose is full of rocks. It comes closer, and there is fuel for one try.", {
        { "Down between the rocks", BOLD, 60, W_FAME, L_LOST, "", "" },
        { "Look for a flat place", CAREFUL, 72, W_NONE, L_CARGO, "", "" },
        { "Drop the cargo first", CLEVER, 74, W_NONE, L_CARGO, "", "" } } },
    { FLIGHT, ALL, 1, BE_TP_LANDING, "Below us there is only a grey cloud. @ cannot see the ground.", {
        { "Trust the numbers", CLEVER, 66, W_SCI, L_LOST, "", "" },
        { "Trust the feeling", BOLD, 60, W_SKILL, L_LOST, "", "" },
        { "Circle until it clears", CAREFUL, 74, W_NONE, L_CARGO, "", "" } } },
    { FLIGHT, ALL, 1, BE_TP_LANDING, "We are down, but the ground is soft. We begin to sink.", {
        { "Everybody out, and pull", STRONG, 64, W_FAME, L_LOST, "", "" },
        { "Throw the load on firm ground", BOLD, 68, W_NONE, L_CARGO, "", "" },
        { "Lay boards under it", CLEVER, 66, W_SKILL, L_CARGO, "", "" } } },
    /* far places: arriving, inside, the heart of it */
    { ROCKS, ALL, 1, BE_TP_ROCKS, "Rocks as large as cities, and between them the way is narrow. Some of them shine.", {
        { "Go to the one that shines", BOLD, 58, W_METAL, L_HURT, "It shines because it is silver.", "It shines because it is hot." },
        { "Follow the slowest one", CAREFUL, 72, W_NONE, L_NONE, "It leads us into the quiet middle.", "It leads us back out." },
        { "Watch how they move", CLEVER, 64, W_SCI, L_GOLD, "They move like a clock.", "We watch for too long." } } },
    { ROCKS, ALL, 2, BE_TP_CAVE, "Somebody was here before us. There are tunnels, and tools made for very small hands.", {
        { "Crawl in", BOLD, 56, W_SECRET, L_HURT, "They left a door ajar for us.", "The tunnel gets smaller, too." },
        { "Take the tools home", CAREFUL, 72, W_SCI, L_NONE, "Nothing we own is as sharp.", "They turn to dust." },
        { "Leave some of our own", KIND, 66, W_FAME, L_NONE, "In the morning they are polished.", "In the morning they are still there." } } },
    { ROCKS, ALL, 3, BE_TP_CAVE, "The richest vein is right in the middle, and the rock above it creaks.", {
        { "Dig, and dig fast", STRONG, 56, W_METAL, L_DEADLY, "It creaks until we are out.", "It stops creaking." },
        { "Take what lies loose", CAREFUL, 74, W_METAL, L_NONE, "Enough for every bag.", "Pretty stones, no more." },
        { "Let the rock do the work", CLEVER, 62, W_METAL, L_HURT, "It cracks open like a nut.", "It cracks on the wrong side." } } },
    { ICE, ALL, 1, BE_TP_ICE, "White, from one end to the other. Under the ice something very large swims along with us.", {
        { "Set down beside it", BOLD, 58, W_SKILL, L_HURT, "It waits, and looks up.", "It turns over, and the ice breaks." },
        { "Lay an ear on the ice", CLEVER, 64, W_SCI, L_NONE, "It counts. It counts us.", "Only a frozen ear." },
        { "Sing to it", KIND, 62, W_SECRET, L_NONE, "It knows the second verse.", "It swims away. Rather fast." } } },
    { ICE, ALL, 2, BE_TP_ICE, "A crack runs right through the camp. There is time for one thing.", {
        { "The people first", KIND, 70, W_FAME, L_GOLD, "Everybody is safe.", "Safe, but the tents are gone." },
        { "Save the food", STRONG, 60, W_FOOD, L_HURT, "Food and people, all there.", "The sacks pull @ along." },
        { "Jump over, and hold a rope", BOLD, 58, W_SKILL, L_DEADLY, "One after the other, they cross.", "The jump is too short." } } },
    { ICE, ALL, 3, BE_TP_LIGHT, "We drill for nine days. Then there is water, warm, and full of small lights.", {
        { "Let @ down on a rope", BOLD, 54, W_SECRET, L_DEADLY, "The lights make way, like a crowd.", "The rope comes up alone, at first." },
        { "Take one cup of it", CAREFUL, 74, W_SCI, L_NONE, "The cup shines all night.", "It is dark by the evening." },
        { "Let down a lamp", CLEVER, 64, W_SCI, L_GOLD, "They answer it, light by light.", "They keep the lamp." } } },
    { SILENT, ALL, 1, BE_TP_SILENT, "It is black, and as long as a chain of mountains. It does not answer. One window is lit.", {
        { "Go to the window", BOLD, 58, W_SECRET, L_HURT, "Somebody has just left the room.", "The window sees us first." },
        { "Go all the way around", CAREFUL, 72, W_SCI, L_GOLD, "We draw it, all nine days of it.", "Nine days, and nothing but black." },
        { "Blink with our lamps", KIND, 62, W_FAME, L_NONE, "It blinks back, once.", "The window goes dark." } } },
    { SILENT, ALL, 2, BE_TP_DOOR, "Inside there are beds for ten thousand people, in long rows. Every one is made.", {
        { "Look under a pillow", CLEVER, 62, W_SECRET, L_NONE, "A letter. It begins with: dear @.", "Dust, folded with care." },
        { "Say our names aloud", KIND, 64, W_SKILL, L_NONE, "Far off, somebody writes them down.", "It is a very long echo." },
        { "Go on, and touch nothing", CAREFUL, 74, W_NONE, L_HURT, "The beds let us pass.", "Something touches us." } } },
    { SILENT, ALL, 3, BE_TP_SILENT, "At the end stands a chair, too large for us. When @ touches it, everything wakes up.", {
        { "Sit down in it", BOLD, 54, W_SCI, L_DEADLY, "For a moment @ knows everything.", "It was not made for us." },
        { "Ask where it comes from", KIND, 60, W_SECRET, L_HURT, "It shows a small blue light.", "It asks the same, much louder." },
        { "Take its log, and leave", CLEVER, 66, W_SCI, L_NONE, "It weighs nothing at all.", "The log is empty. It waits." } } },
};
enum { SCENES = sizeof(k_scene) / sizeof(k_scene[0]) };
_Static_assert(SCENES <= 96, "ext6.seen has a bit for each scene");

// how a journey ends, after few, some or many good steps: two answers, each with its gain
typedef struct { uint8_t pic; const char *text; struct { const char *say; uint8_t win; int16_t v; } o[2]; } end_t;
static const end_t k_end[BE_TR_COUNT][3] = {
    [BE_TR_RUIN] = {
        { BE_TP_RUIN, "@ comes home thin and silent, with one painted shard. It is still beautiful.", { { "Hang it in the great hall", W_FAME, 10 }, { "Sell it", W_GOLD, 80 } } },
        { BE_TP_BOOK, "@ comes home with a chest of old writing. Half of it is about things we have yet to invent.", { { "Give it to the scholars", W_SCI, 260 }, { "Sell copies of it", W_GOLD, 220 } } },
        { BE_TP_BOOK, "@ has found the lost library, whole. Every morning carts leave # to bring it home.", { { "Open it to the whole world", W_FRIENDS, 15 }, { "Keep it for our scholars", W_SCI, 600 } } } },
    [BE_TR_WRECK] = {
        { BE_TP_WRECK, "All that @ brings home is a bag of strange screws. They never rust.", { { "Melt them down", W_METAL, 80 }, { "One for every school", W_SCI, 80 } } },
        { BE_TP_WRECK, "Twenty carts of good metal roll into # behind @, and one locked box.", { { "Use the metal", W_METAL, 320 }, { "Open the box", W_BOX, 1 } } },
        { BE_TP_WRECK, "The wreck can be mended. @ has slept in it for a week, and says that it dreams.", { { "Mend it", W_ROCKET, 1 }, { "Take it apart", W_METAL, 550 } } } },
    [BE_TR_LIGHT] = {
        { BE_TP_CAMP, "In the morning the light was gone. @ does not talk about it, but has a new song.", { { "Learn the song", W_MOOD, 4 }, { "Ask, and write it all down", W_SCI, 90 } } },
        { BE_TP_LIGHT, "The light has followed @ home. At night it stands over #, and nobody there falls ill.", { { "Let it stay", W_HEALTH, 12 }, { "Study it", W_SCI, 280 } } },
        { BE_TP_LIGHT, "The light has told @ where it comes from, and that it was sent to look for us.", { { "Tell everybody", W_FAME, 60 }, { "Tell only the scholars", W_SCI, 550 } } } },
    [BE_TR_ROCKS] = {
        { BE_TP_ROCKS, "They come home with full pockets and tired eyes.", { { "Let them keep it", W_MOOD, 5 }, { "Into the treasury", W_GOLD, 150 } } },
        { BE_TP_ROCKS, "They come home deep in the water of their own luck: metal, as much as they could carry.", { { "Build with it", W_METAL, 600 }, { "Sell it", W_GOLD, 450 } } },
        { BE_TP_ROCKS, "@ has brought a whole rock home, as tame as a cow. It will feed our mines for years.", { { "Mine it", W_METAL, 1300 }, { "Sell shares in it", W_GOLD, 1000 } } } },
    [BE_TR_ICE] = {
        { BE_TP_ICE, "They come home without the drill and without nine toes, but in a good mood.", { { "Hold a feast for them", W_MOOD, 6 }, { "Ask what went wrong", W_SCI, 200 } } },
        { BE_TP_LIGHT, "One cup of that water stands on a table now. It is alive.", { { "Give it to the doctors", W_HEALTH, 15 }, { "Give it to the scholars", W_SCI, 700 } } },
        { BE_TP_ICE, "They came up to the hole in the ice and looked at us for a long time. We were the strange ones.", { { "Promise to leave them alone", W_FAME, 120 }, { "Ask if we may come back", W_SCI, 1100 } } } },
    [BE_TR_SILENT] = {
        { BE_TP_SILENT, "It went on without us. @ still hears it at night, and says that it hums.", { { "Hum along", W_MOOD, 6 }, { "Write down every sound", W_SCI, 350 } } },
        { BE_TP_SILENT, "We have its log. It is a list of worlds. Ours is on it, and it is crossed out.", { { "Tell everybody", W_FRIENDS, 20 }, { "Tell only the scholars", W_SCI, 900 } } },
        { BE_TP_SILENT, "It has turned around, and follows us home. It waits high above, and asks for nothing.", { { "Learn from it", W_SHIP, 1 }, { "Ask it to guard us", W_ARMY, 500 } } } },
};

/* ------------------------------------------------------------------ */
/* the traveller                                                       */
/* ------------------------------------------------------------------ */
const char *be_trip_name(int era, int kind)
{
    static const char *const land[4] = { "", "The ruins", "The wreck", "The strange light" };
    static const char *const far[BE_ERA_COUNT][3] = { { "The asteroid field", "The ice moon", "The silent ship" }, { "The floating rocks", "The frozen lake above", "The sleeping giant" },
                                                      { "The iron reefs", "The white sea", "The black ship" }, { "The broken ring", "The ice moon", "The last station" },
                                                      { "The drifting rocks", "The ice above", "The black ark" } };
    if (kind >= BE_TR_RUIN && kind <= BE_TR_LIGHT) return land[kind];
    if (kind >= BE_TR_ROCKS && kind <= BE_TR_SILENT) return far[era % BE_ERA_COUNT][kind - BE_TR_ROCKS];
    return kind == BE_TR_MOON || kind == BE_TR_MARS ? "The flight" : "";
}
static const char *way_name(int w) { static const char *const n[WAYS] = { "Bold", "Careful", "Clever", "Kind", "Strong" }; return n[w % WAYS]; }
static bool flight(int kind) { return kind == BE_TR_MOON || kind == BE_TR_MARS; }
static bool far_kind(int kind) { return kind >= BE_TR_ROCKS && kind <= BE_TR_SILENT; }
static int steps_of(int kind) { return kind == BE_TR_MOON ? 2 : kind == BE_TR_MARS ? 3 : far_kind(kind) ? 5 : 4; }
int be_trip_steps(const be_game_t *g) { return steps_of(g->ext6.trip); }
int be_traveller(const be_game_t *g) { return g->ext6.trip && g->ext6.who ? g->ext6.who - 1 : -1; }

static bool role_fits(int role, int way)
{
    static const uint8_t fit[BE_R_COUNT] = { 1 << CAREFUL | 1 << KIND, 1 << STRONG | 1 << CAREFUL, 1 << CLEVER, 1 << KIND | 1 << CLEVER, 1 << STRONG | 1 << BOLD, 1 << BOLD | 1 << CLEVER };
    return role < BE_R_COUNT && (fit[role] >> way & 1);
}
static int trait_of(const be_game_t *g, int i) { const be_citizen_t *c = &g->cit[i]; return (c->trait ? c->trait - 1 : (c->first[0] + i) % 16) & 15; }
// 1 helps, -1 is in the way
static int trait_fits(int trait, int way)
{
    static const uint8_t good[16] = { BOLD, STRONG, KIND, STRONG, CLEVER, KIND, CAREFUL, CLEVER, BOLD, KIND, BOLD, BOLD, CLEVER, CAREFUL, CAREFUL, KIND };
    static const uint8_t bad[16] = { WAYS, WAYS, WAYS, KIND, WAYS, WAYS, BOLD, WAYS, CAREFUL, WAYS, CAREFUL, WAYS, WAYS, WAYS, KIND, STRONG };
    return good[trait] == way ? 1 : bad[trait] == way ? -1 : 0;
}
static int odds_of(const be_game_t *g, int who, int way, int base)
{
    int v = base - g->ext5.diff * 5;
    if (who >= 0) {
        const be_citizen_t *c = &g->cit[who];
        v += clampi((c->skill - 25) / 4, -6, 14) + (role_fits(c->role, way) ? 10 : 0) + trait_fits(trait_of(g, who), way) * 12;
        if (c->age > 55 && (way == STRONG || way == BOLD)) v -= 10;
        if (c->health < 40) v -= 10;
    }
    v += house_luck(g);
    if (flight(g->ext6.trip) && g->ext6.load == BE_LOAD_PARTS) v += 12;
    return clampi(v, 8, 92);
}
static bool can_go(const be_game_t *g, int i)
{
    const be_citizen_t *c = &g->cit[i];
    return c->used && c->age >= 17 && c->age <= 66 && c->health >= 35 && g->city[c->city].used && g->city[c->city].owner == BE_PLAYER;
}
// who should go: the best for this kind of place, then the next ones. Fills up to max, returns how many
int be_trip_people(const be_game_t *g, int kind, int16_t *out, int max)
{
    static const uint8_t need[BE_TR_COUNT][2] = { [BE_TR_RUIN] = { CLEVER, STRONG }, [BE_TR_WRECK] = { STRONG, CLEVER }, [BE_TR_LIGHT] = { KIND, BOLD }, [BE_TR_ROCKS] = { STRONG, BOLD }, [BE_TR_ICE] = { CAREFUL, KIND }, [BE_TR_SILENT] = { CLEVER, BOLD } };
    int n = 0;
    while (n < max) {
        int best = -1, bs = -1000;
        for (int i = 0; i < BE_CITIZENS; i++) {
            const be_citizen_t *c = &g->cit[i];
            bool had = false;
            for (int k = 0; k < n; k++) had = had || out[k] == i || (g->cit[out[k]].role == c->role && !far_kind(kind));     // people of different trades
            if (had || !can_go(g, i)) continue;
            int s = odds_of(g, i, need[kind][0], 50) * 2 + odds_of(g, i, need[kind][1], 50) + (c->fav ? 12 : 0) + (c->flags & BE_CF_EXPLORER ? 8 : 0) - (c->title ? 15 : 0);
            if (far_kind(kind)) s += (g->city[c->city].site != BE_SITE_EARTH ? 60 : 0) + (c->role == BE_R_ASTRONAUT ? 30 : 0);
            if (s > bs) { bs = s; best = i; }
        }
        if (best < 0) break;
        out[n++] = (int16_t)best;
    }
    return n;
}
void be_trip_fit(const be_game_t *g, int cit, char *buf, size_t n)       // "Good at: Bold, Clever"
{
    size_t k = (size_t)snprintf(buf, n, "%s, %d. ", be_role_name(g->cit[cit].role), g->cit[cit].age);
    int m = 0;
    for (int w = 0; w < WAYS && k < n; w++)
        if (role_fits(g->cit[cit].role, w) || trait_fits(trait_of(g, cit), w) > 0) k += (size_t)snprintf(buf + k, n - k, "%s%s", m++ ? ", " : "Good at being ", (const char *[]){ "bold", "careful", "clever", "kind", "strong" }[w]);
    if (k < n) snprintf(buf + k, n - k, ". %s", be_trait_name(&g->cit[cit], cit));
}

/* ------------------------------------------------------------------ */
/* the story of one journey                                            */
/* ------------------------------------------------------------------ */
static int stage_of(const be_ext6_t *T)
{
    if (T->trip == BE_TR_MARS) return T->step < 2 ? 0 : 1;
    return T->step;
}
static bool at_end(const be_ext6_t *T) { return !flight(T->trip) && T->step >= steps_of(T->trip) - 1; }
static void pick_scene(be_game_t *g)
{
    be_ext6_t *T = &g->ext6;
    if (at_end(T)) return;
    for (int pass = 0; pass < 2; pass++) {
        int list[SCENES], n = 0;
        for (int i = 0; i < SCENES; i++)
            if ((k_scene[i].where >> T->trip & 1) && k_scene[i].stage == stage_of(T) && (k_scene[i].era >> g->era & 1) && !(T->seen[i / 32] >> (i % 32) & 1)) list[n++] = i;
        if (n) { T->scene = (uint8_t)list[rnd(g, n)]; T->seen[T->scene / 32] |= 1u << (T->scene % 32); return; }
        for (int i = 0; i < SCENES; i++)             // all told: from the beginning again
            if ((k_scene[i].where >> T->trip & 1) && k_scene[i].stage == stage_of(T)) T->seen[i / 32] &= ~(1u << (i % 32));
    }
}
static const scene_t *scene_of(const be_game_t *g) { return &k_scene[g->ext6.scene % SCENES]; }
static const end_t *end_of(const be_game_t *g)
{
    int k = g->ext6.trip % BE_TR_COUNT, top = steps_of(k) - 1, good = g->ext6.good;
    return &k_end[k][good >= top ? 2 : good * 2 >= top ? 1 : 0];
}
const char *be_trip_who(const be_game_t *g) { int i = be_traveller(g); return i >= 0 && g->cit[i].used ? g->cit[i].first : "the captain"; }

static void tell(const be_game_t *g, char *buf, size_t n, const char *t, const char *who, int city)
{
    size_t k = strlen(buf);
    bool start = true;
    for (; *t && k + 1 < n; t++) {
        const char *s = *t == '@' ? who : *t == '#' ? g->city[city % BE_CITIES].name : NULL;
        if (!s) { buf[k++] = *t; start = *t == '.'  || (start && *t == ' '); continue; }
        for (; *s && k + 1 < n; s++) { buf[k++] = start && *s >= 'a' && *s <= 'z' ? (char)(*s - 32) : *s; start = false; }
    }
    buf[k < n ? k : n - 1] = 0;
}
static void trip_end(be_game_t *g)
{
    be_ext6_t *T = &g->ext6;
    if (flight(T->trip)) T->load = 0;
    T->trip = T->step = T->good = T->who = T->said = 0;
}
static void hurt(be_game_t *g, int i, int by)
{
    be_citizen_t *c = &g->cit[i];
    c->health = (uint8_t)clampi(c->health - by, 5, 100);
    c->flags |= BE_CF_SCARRED;
}
static void win(be_game_t *g, int what, int v, int who, int city)
{
    be_nation_t *P = &g->nation[0];
    be_city_t *c = &g->city[city % BE_CITIES];
    switch (what) {
    case W_GOLD: P->gold += v; break;
    case W_SCI: P->science += v; break;
    case W_METAL: P->metal += v; break;
    case W_FOOD: P->food += v; break;
    case W_FUEL: P->fuel += v; break;
    case W_FAME: add_prestige(g, 0, v); break;
    case W_MOOD: realm_mood(g, v); break;
    case W_HEALTH: for (int i = 0; i < BE_CITIES; i++) if (g->city[i].used && g->city[i].owner == BE_PLAYER) add_health(&g->city[i], v); add_mood(c, 10); break;
    case W_ARMY: P->army += v; add_prestige(g, 0, 40); break;
    case W_FRIENDS: add_prestige(g, 0, v * 2); for (int n = 1; n < BE_NATIONS; n++) if (g->nation[n].alive) rel_add(g, n, 0, v); break;
    case W_SKILL: if (who >= 0) g->cit[who].skill = (uint8_t)clampi(g->cit[who].skill + v, 0, 100); break;
    case W_SECRET: P->science += v; if (who >= 0 && !(g->cit[who].flags & BE_CF_SECRET) && rnd(g, 5) < 2) { g->cit[who].flags |= BE_CF_SECRET; echo_add(g, BE_E_SECRET, who, g->ext6.trip, 3, 9); } break;
    case W_SHIP: if (g->ext4.ship + 1 < BE_SHIP_PARTS) g->ext4.ship++; P->science += 900; break;
    case W_ROCKET: if (be_has_tech(g, BE_T_ROCKETRY) && g->rockets < 3) g->rockets++; else P->science += 450; P->fuel += 150; break;
    default: break;
    }
}
static void answer(be_game_t *g, int opt)            // rolls the dice, and does what follows
{
    be_ext6_t *T = &g->ext6;
    be_nation_t *P = &g->nation[0];
    int who = be_traveller(g);
    const ans_t *a = &scene_of(g)->a[opt];
    static const int16_t gain[] = { [W_GOLD] = 60, [W_SCI] = 60, [W_METAL] = 60, [W_FOOD] = 60, [W_FUEL] = 40, [W_SKILL] = 6, [W_SECRET] = 40, [W_FAME] = 10 };
    be_mission_t *m = flight(T->trip) ? &g->mis[T->slot % BE_MISSIONS] : NULL;
    bool ok = rnd(g, 100) < odds_of(g, who, a->way, a->odds);
    T->said = (uint8_t)(1 + opt * 2 + ok);
    T->told = T->scene;
    if (ok) {
        T->good++;
        if (a->win) win(g, a->win, gain[a->win] * (far_kind(T->trip) ? 2 : 1), who, T->city);
        return;
    }
    switch (a->lose) {
    case L_HURT: if (who >= 0) hurt(g, who, 14); break;
    case L_DEADLY:
        if (who >= 0) {
            bool dies = g->cit[who].health < 25 || rnd(g, 100) < 22 + g->ext5.diff * 8;
            if (dies) { T->said = 0; T->lost = 1; } else hurt(g, who, 30);
        }
        break;
    case L_GOLD: P->gold = P->gold > 40 ? P->gold - 40 : 0; break;
    case L_CARGO: if (m) m->cargo = (int16_t)(m->cargo * 2 / 3); else { P->food = P->food > 60 ? P->food - 60 : 0; } break;
    case L_LOST:
        if (m) { int n = 2 + rnd(g, 3); if (n >= m->crew) n = m->crew - 1; m->crew = (uint8_t)(m->crew - n); g->died += (uint32_t)n; }
        if (who >= 0) hurt(g, who, 10);
        break;
    default: break;
    }
}

static bool flight_over(be_game_t *g, const char **msg)
{
    be_ext6_t *T = &g->ext6;
    int who = be_traveller(g), top = steps_of(T->trip);
    be_mission_t *m = &g->mis[T->slot % BE_MISSIONS];
    if (T->good >= top) { add_prestige(g, 0, 20); g->nation[0].science += 80; m->cargo = (int16_t)(m->cargo + 40); *msg = "A perfect flight!"; }
    else *msg = T->said & 1 ? "Down, but at a price" : "Safe on the ground";
    if (who >= 0) { be_citizen_t *c = &g->cit[who]; c->skill = (uint8_t)clampi(c->skill + 2 + T->good * 2, 0, 100); c->flags |= BE_CF_EXPLORER; }
    be_log(g, T->good * 2 >= top ? BE_LOG_SPACE : BE_LOG_BAD, "The crew comes down: %d of them, %d supplies", m->crew, m->cargo);
    T->done_n = (uint8_t)clampi(T->done_n + 1, 0, 250);
    m->eta = 1;
    trip_end(g);
    return true;
}

static bool trip_decide(be_game_t *g, int opt, const char **msg)
{
    be_ext6_t *T = &g->ext6;
    int who = be_traveller(g), kind = T->trip;
    static char say[48];
    if (at_end(T)) {
        const end_t *e = end_of(g);
        int o = opt == 1, what = e->o[o].win, v = e->o[o].v;
        if (what == W_BOX) { what = rnd(g, 3) ? W_SCI : W_GOLD; v = 450; snprintf(say, sizeof(say), what == W_SCI ? "Maps of places nobody knows: +450 science" : "Old gold: +450"); }
        else snprintf(say, sizeof(say), what == W_GOLD ? "+%d gold" : what == W_SCI ? "+%d science" : what == W_METAL ? "+%d metal" : what == W_ARMY ? "+%d soldiers" : what == W_SHIP ? "It teaches us to build a star ship" :
                      what == W_ROCKET ? "It flies again" : what == W_MOOD ? "The whole realm smiles" : what == W_HEALTH ? "Our cities are healthier" : "The world talks about us", v);
        win(g, what, v, who, T->city);
        *msg = say;
        if (who >= 0) {
            be_citizen_t *c = &g->cit[who];
            c->skill = (uint8_t)clampi(c->skill + 3 + T->good * 3, 0, 100);
            c->flags |= BE_CF_EXPLORER;
            be_log(g, BE_LOG_FAMILY, "%s %s is back from a long journey", c->first, g->fam[c->family].name);
        }
        if (far_kind(kind)) {
            int k = kind - BE_TR_ROCKS;
            if (!(T->far >> k & 1)) add_prestige(g, 0, 60);
            if (T->good * 2 >= steps_of(kind) - 1) T->far |= (uint8_t)(1u << k);
            T->far_cd[k] = 72;
        }
        T->done_n = (uint8_t)clampi(T->done_n + 1, 0, 250);
        trip_end(g);
        return true;
    }
    answer(g, clampi(opt, 0, 2));
    if (T->lost) {                                   // they do not come home
        T->lost = 0;
        snprintf(say, sizeof(say), "%s will not come home", g->cit[who].first);
        *msg = say;
        deed(g, BE_DE_HERO, kind, 0, g->cit[who].first);
        kill_citizen(g, who, "is lost on a journey");
        add_prestige(g, 0, 10);
        if (far_kind(kind)) T->far_cd[kind - BE_TR_ROCKS] = 48;
        trip_end(g);
        return true;
    }
    T->step++;
    if (flight(kind) && T->step >= steps_of(kind)) return flight_over(g, msg);
    pick_scene(g);
    return false;                                    // the next picture follows at once
}

/* ------------------------------------------------------------------ */
/* setting off                                                         */
/* ------------------------------------------------------------------ */
enum { SEND_GOLD = 30 };
static const struct { uint8_t fuel; uint8_t gold; } k_far[3] = { { 60, 100 }, { 100, 150 }, { 140, 200 } };
int be_far_kind(int k) { return BE_TR_ROCKS + k % 3; }
void be_far_cost(int k, int *gold, int *fuel) { *gold = k_far[k % 3].gold; *fuel = k_far[k % 3].fuel; }
bool be_far_can(const be_game_t *g, int k, const char **why)
{
    static char wait[32];
    const be_nation_t *P = &g->nation[0];
    const char *w = NULL;
    k %= 3;
    if (k == 0 && !g->moon_city && !g->mars_city) w = "Needs a colony on the Moon";
    else if (k > 0 && !g->mars_city) w = "Needs a colony on Mars";
    else if (k == 1 && !be_has_tech(g, BE_T_NUCLEAR_DRIVE)) w = "Needs Nuclear Drive";
    else if (k == 2 && !(g->ext6.far & 2)) w = "Nobody knows the way yet";
    else if (g->ext6.trip) w = "One journey at a time";
    else if (g->ext6.far_cd[k]) { snprintf(wait, sizeof(wait), "The crews rest for %d months", g->ext6.far_cd[k]); w = wait; }
    else if (!g->rockets) w = "Needs a rocket on the pad";
    else if (P->fuel < k_far[k].fuel) w = "Not enough fuel";
    else if (P->gold < k_far[k].gold) w = "Not enough gold";
    *why = w;
    return !w;
}
// target 0 .. BE_PLACES - 1: a place on the map; BE_FAR + k: a far place
bool be_act_trip(be_game_t *g, int target, int cit, const char **msg)
{
    be_ext6_t *T = &g->ext6;
    if (T->trip) { *msg = "One journey at a time"; return false; }
    if (cit < 0 || cit >= BE_CITIZENS || !can_go(g, cit)) { *msg = "They can't go"; return false; }
    if (target >= BE_FAR) {
        int k = (target - BE_FAR) % 3;
        const char *why;
        if (!be_far_can(g, k, &why)) { *msg = why; return false; }
        g->nation[0].gold -= k_far[k].gold; g->nation[0].fuel -= k_far[k].fuel;
        g->rockets--;
        T->trip = (uint8_t)be_far_kind(k);
        T->due = (uint16_t)(g->months + (be_has_tech(g, BE_T_NUCLEAR_DRIVE) ? 3 : 4));
        T->city = g->cit[cit].city;
        g->launch_fx = 2;
        be_log(g, BE_LOG_SPACE, "%s sets off, further than anybody before", g->cit[cit].first);
    } else {
        if (target < 0 || target >= BE_PLACES || !T->place[target].kind) { *msg = "Nothing is there"; return false; }
        if (!pay(g, SEND_GOLD, msg)) return false;
        T->trip = T->place[target].kind;
        T->due = (uint16_t)(g->months + 2);
        T->city = T->place[target].city;
        be_log(g, BE_LOG_INFO, "%s sets off to look at a strange place", g->cit[cit].first);
    }
    T->slot = (uint8_t)target;
    T->who = (uint8_t)(cit + 1);
    T->step = T->good = T->said = 0;
    *msg = "A good journey!";
    return true;
}
// a crewed flight: the first to each world, and some of the later ones, have a story
void trip_flight(be_game_t *g, int mission, int cmd)
{
    be_ext6_t *T = &g->ext6;
    be_mission_t *m = &g->mis[mission];
    bool mars = m->kind == BE_M_MARS_CREW;
    int src = random_city_of(g, 0);
    if (flight(T->trip)) return;                     // the load on board belongs to the other one
    if (T->load == BE_LOAD_FOOD) m->cargo = (int16_t)(m->cargo + 60);
    if (T->load == BE_LOAD_PEOPLE && src >= 0 && g->city[src].pop > 200) { m->crew = (uint8_t)(m->crew + 4); g->city[src].pop -= 4; }
    if (T->trip || ((mars ? g->mars_city : g->moon_city) && rnd(g, 100) >= 35)) { T->load = 0; return; }
    T->trip = mars ? BE_TR_MARS : BE_TR_MOON;
    T->slot = (uint8_t)mission;
    T->who = (uint8_t)(cmd >= 0 ? cmd + 1 : 0);
    T->step = T->good = T->said = 0;
    T->city = (uint8_t)(src < 0 ? 0 : src);
    T->due = (uint16_t)(g->months + 1);
    if (m->eta < 2) m->eta = 2;
}
bool trip_holds(const be_game_t *g, int mission) { return flight(g->ext6.trip) && g->ext6.slot == mission; }     // it lands when its story is over
void trip_rocket_ready(be_game_t *g, bool crew, bool first)
{
    if (crew && g->decision == BE_D_NONE && !g->ext6.trip && !g->ext6.load && (first || rnd(g, 3) == 0)) { g->decision = BE_D_LOAD; g->d_a = 0; }
}

static void new_place(be_game_t *g)
{
    be_ext6_t *T = &g->ext6;
    int s = -1;
    for (int i = 0; i < BE_PLACES; i++) if (!T->place[i].kind) s = i;
    T->place_due = (uint16_t)(g->months + (40 + rnd(g, 40)) / (be_twist(g, BE_TW_RUINS) ? 2 : 1));
    if (s < 0) return;
    for (int t = 0; t < 80; t++) {
        int x = 2 + rnd(g, BE_MAP_W - 7), y = 2 + rnd(g, BE_MAP_H - 5), near = -1, nd = 1 << 20;
        if (be_terrain(g, x, y) < BE_TER_PLAIN || be_scar_at(g, x, y)) continue;
        bool free = true;
        for (int i = 0; i < BE_CITIES && free; i++) {
            const be_city_t *c = &g->city[i];
            if (!c->used || c->site != BE_SITE_EARTH) continue;
            int d = (c->x - x) * (c->x - x) + (c->y - y) * (c->y - y);
            if (d < 8) free = false;
            if (c->owner == BE_PLAYER && d < nd) { nd = d; near = i; }
        }
        for (int i = 0; i < BE_PLACES && free; i++) if (T->place[i].kind && (T->place[i].x - x) * (T->place[i].x - x) + (T->place[i].y - y) * (T->place[i].y - y) < 10) free = false;
        if (!free || near < 0 || nd > 90) continue;
        int kind = BE_TR_RUIN + rnd(g, 3);
        for (int i = 0; i < BE_PLACES; i++) if (T->place[i].kind == kind || T->last == kind) { kind = BE_TR_RUIN + kind % 3; break; }
        T->place[s] = (be_place_t){ (uint8_t)kind, (uint8_t)x, (uint8_t)y, (uint8_t)near };
        T->last = (uint8_t)kind;
        g->decision = BE_D_PLACE; g->d_a = (uint8_t)s;
        return;
    }
    T->place_due = (uint16_t)(g->months + 6);
}
void trip_step(be_game_t *g)
{
    be_ext6_t *T = &g->ext6;
    for (int k = 0; k < 3; k++) if (T->far_cd[k]) T->far_cd[k]--;
    if (T->trip) {
        int who = be_traveller(g);
        if (flight(T->trip) && who >= 0 && !g->cit[who].used) T->who = 0;
        if (flight(T->trip) ? !g->mis[T->slot % BE_MISSIONS].used : who < 0 || !g->cit[who].used || g->city[g->cit[who].city].owner != BE_PLAYER) { be_log(g, BE_LOG_BAD, "The journey ends before its time"); trip_end(g); return; }
        if (g->decision != BE_D_NONE || g->ext.ended == 1 || g->months < T->due) return;
        if (!T->step && !T->said) { pick_scene(g); if (T->trip <= BE_TR_LIGHT) T->place[T->slot % BE_PLACES].kind = 0; }     // found: the sign on the map goes
        g->decision = BE_D_TRIP; g->d_a = T->trip; g->d_b = T->step;
        return;
    }
    if (g->decision != BE_D_NONE || g->ext.ended == 1 || be_nation_cities(g, 0) == 0) return;
    if (!T->place_due) { T->place_due = (uint16_t)(g->months + 10 + rnd(g, 12)); return; }
    if (g->months >= T->place_due && !quiet(g)) new_place(g);
}

/* ------------------------------------------------------------------ */
/* questions                                                           */
/* ------------------------------------------------------------------ */
bool is_trip_decision(int d) { return d == BE_D_PLACE || d == BE_D_LOAD || d == BE_D_TRIP; }
int be_decision_options(const be_game_t *g)
{
    if (is_house_decision(g->decision)) return house_options(g);
    if (is_war_decision(g->decision)) return war_options(g);
    if (g->decision == BE_D_TRIP) return at_end(&g->ext6) ? 2 : 3;
    if (g->decision == BE_D_LOAD) return 3;
    if (g->decision == BE_D_PLACE) { int16_t p[2]; return 1 + be_trip_people(g, g->ext6.place[g->d_a % BE_PLACES].kind, p, 2); }
    return 2;
}
int be_trip_pic(const be_game_t *g) { return at_end(&g->ext6) ? end_of(g)->pic : scene_of(g)->pic; }
int be_place_pic(int kind)
{
    static const uint8_t of[BE_TR_COUNT] = { [BE_TR_RUIN] = BE_TP_RUIN, [BE_TR_WRECK] = BE_TP_WRECK, [BE_TR_LIGHT] = BE_TP_LIGHT, [BE_TR_MOON] = BE_TP_LANDING, [BE_TR_MARS] = BE_TP_LANDING, [BE_TR_ROCKS] = BE_TP_ROCKS, [BE_TR_ICE] = BE_TP_ICE, [BE_TR_SILENT] = BE_TP_SILENT };
    return of[kind % BE_TR_COUNT];
}
void be_place_text(const be_game_t *g, int kind, int city, char *buf, size_t n)
{
    static const char *const t[BE_TR_COUNT] = { "",
        "Shepherds near # have seen walls in the hills that are on no map. Somebody should go and look.",
        "Long ago something large fell from the sky near #. After the last rain it looks out of the ground.",
        "For nine nights a light has stood over the land near #. It does not move, and dogs will not go there.", "", "",
        "Rocks full of metal, and nobody has ever counted them. It is a long way, and a narrow one.",
        "All of it is ice. Something under it moves, and it moves in circles, like somebody who waits.",
        "It has been out there for longer than there are people. Those who came close heard it breathe." };
    buf[0] = 0;
    tell(g, buf, n, t[kind % BE_TR_COUNT], "", city);
}
bool trip_text(const be_game_t *g, char *buf, size_t n)
{
    const be_ext6_t *T = &g->ext6;
    buf[0] = 0;
    switch (g->decision) {
    case BE_D_PLACE: { const be_place_t *p = &T->place[g->d_a % BE_PLACES]; be_place_text(g, p->kind, p->city, buf, n); return true; }
    case BE_D_LOAD: snprintf(buf, n, "A new rocket stands ready for its crew. There is room for one thing more. What do they take along?"); return true;
    case BE_D_TRIP:
        if (T->said) {                               // what came of the last answer
            const ans_t *a = &k_scene[T->told % SCENES].a[(T->said - 1) / 2 % 3];
            tell(g, buf, n, (T->said - 1) & 1 ? a->good : a->bad, be_trip_who(g), T->city);
            if (buf[0]) tell(g, buf, n, "\n\n", "", 0);
        }
        tell(g, buf, n, at_end(T) ? end_of(g)->text : scene_of(g)->text, be_trip_who(g), T->city);
        return true;
    default: return false;
    }
}
const char *trip_option(const be_game_t *g, int opt)
{
    static char say[48];
    const be_ext6_t *T = &g->ext6;
    if (g->decision == BE_D_LOAD) return opt == 0 ? "More food" : opt == 1 ? "Spare parts" : "More people";
    if (g->decision == BE_D_PLACE) {
        int16_t p[2];
        int n = be_trip_people(g, T->place[g->d_a % BE_PLACES].kind, p, 2), k = opt == 2;
        if (opt == 1 || k >= n) return opt == 1 ? "Later. It stays on the map" : "Look at it from far away";
        snprintf(say, sizeof(say), "Send %s (-%d gold)", g->cit[p[k]].first, SEND_GOLD);
        return say;
    }
    if (at_end(T)) return end_of(g)->o[opt == 1].say;
    say[0] = 0;
    tell(g, say, sizeof(say), scene_of(g)->a[clampi(opt, 0, 2)].say, be_trip_who(g), T->city);
    return say;
}
void be_decision_hint(const be_game_t *g, int opt, char *buf, size_t n)
{
    const be_ext6_t *T = &g->ext6;
    buf[0] = 0;
    if (is_house_decision(g->decision)) { house_hint(g, opt, buf, n); return; }
    if (is_war_decision(g->decision)) { war_hint(g, opt, buf, n); return; }
    if (g->decision == BE_D_LOAD) { snprintf(buf, n, opt == 0 ? "60 more supplies" : opt == 1 ? "All goes a little better on the way" : "4 more people"); return; }
    if (g->decision == BE_D_PLACE) {
        int16_t p[2];
        int c = be_trip_people(g, T->place[g->d_a % BE_PLACES].kind, p, 2), k = opt == 2;
        if (opt != 1 && k < c) be_trip_fit(g, p[k], buf, n);
        else if (opt == 1) snprintf(buf, n, "Touch its sign there when you are ready");
        return;
    }
    if (g->decision != BE_D_TRIP || at_end(T)) return;
    const ans_t *a = &scene_of(g)->a[clampi(opt, 0, 2)];
    int who = be_traveller(g), k = snprintf(buf, n, "%s: %d%%", way_name(a->way), odds_of(g, who, a->way, a->odds));
    if (who < 0) return;
    int fit = trait_fits(trait_of(g, who), a->way);
    bool role = role_fits(g->cit[who].role, a->way);
    if (role) k += snprintf(buf + k, n - (size_t)k, ". Work for a %s", be_role_name(g->cit[who].role));
    if (fit) snprintf(buf + k, n - (size_t)k, ". %s%s", fit < 0 ? "But: " : "", be_trait_name(&g->cit[who], who));
}
// 0: can't be paid; 1: answered; 2: answered, and the next picture is already there
int trip_answer(be_game_t *g, int opt, const char **msg)
{
    be_ext6_t *T = &g->ext6;
    switch (g->decision) {
    case BE_D_PLACE: {
        int16_t p[2];
        int s = g->d_a % BE_PLACES, n = be_trip_people(g, T->place[s].kind, p, 2), k = opt == 2;
        if (opt == 1 || k >= n) { *msg = "It stays on the map"; return 1; }
        return be_act_trip(g, s, p[k], msg);
    }
    case BE_D_LOAD: T->load = (uint8_t)(opt == 0 ? BE_LOAD_FOOD : opt == 1 ? BE_LOAD_PARTS : BE_LOAD_PEOPLE); *msg = "On board"; return 1;
    default:
        if (trip_decide(g, opt, msg)) return 1;
        g->d_b = T->step;
        return 2;
    }
}
