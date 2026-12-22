// Offline test of Convenient Cows, without the game. Runs in a few seconds.
//
//   test_cows <image.bin>
//
// image.bin: the game's image copied out of a D2RLoader process (an offset in the file is an offset in the image; the
// game's code is packed on disk). The copies on this PC are of build 3.4.95041 under D2RLoader 1.3.1-beta
// (D2R-plugin-ports\reference\game-image-3.4.95041-under-loader-1.3.1.bin) and under D2RLoader 1.4.1-beta - the same
// game code except where the loader redirects calls; the bytes the plugin checks leave the targets of such calls open.
// The copy's pointers are those of the process it came from: the test moves them to where the copy is in memory.
//
// Part 1, the search: everything is found at the places read by hand, and a copy damaged in any one place the plugin
//         relies on is refused (with a reason) - the plugin then hooks nothing. A copy damaged in a place only the
//         portal's name relies on still gives everything else: only the name is left out (with a reason).
// Part 2, the decisions on a made-up game: fake game, units, rooms and quest records, and stand-ins for the game's
//         routines (they keep a record of how they were called). The cow in Tristram set off by an eligible player
//         opens exactly one portal with the cube's arguments, gives it level 39 for its name and sets the game's flag;
//         every other case leaves the game's routine's result alone and opens nothing.
// Part 3, the settings file.
//
// Build: build.ps1 (it builds build\test_cows.exe); run: build\test_cows.exe <image.bin>
// (set CONVENIENT_COWS_ECHO=1 to see the plugin's log lines as well)
#include "../src/convenient-cows.cpp"

#include <cstdlib>
#include <string>
#include <vector>

namespace {

int g_passed = 0, g_failed = 0;
std::vector<std::string> g_log;

void check(bool ok, const char* what) {
  if (ok) {
    ++g_passed;
  } else {
    ++g_failed;
    std::printf("  FAILED: %s\n", what);
  }
}

void sink(bool warn, const char* text) {
  g_log.push_back(std::string(warn ? "W " : "I ") + text);
  if (std::getenv("CONVENIENT_COWS_ECHO")) std::printf("    log: %s%s\n", warn ? "(warn) " : "", text);
}

bool logged(const char* part) {
  for (const auto& line : g_log)
    if (line.find(part) != std::string::npos) return true;
  return false;
}

// --- part 1 ----------------------------------------------------------------------------------------------------------
uint8_t* g_image = nullptr;
size_t g_image_size = 0;

void rebase_pointers() {
  const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(g_image);
  const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(g_image + dos->e_lfanew);
  const uint64_t from = nt->OptionalHeader.ImageBase, size = nt->OptionalHeader.SizeOfImage;
  const uint64_t to = reinterpret_cast<uintptr_t>(g_image);
  const IMAGE_SECTION_HEADER* s = IMAGE_FIRST_SECTION(nt);
  size_t moved = 0;
  for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++s) {
    if (std::memcmp(s->Name, ".rdata", 6) != 0 && std::memcmp(s->Name, ".data", 5) != 0) continue;
    for (size_t at = s->VirtualAddress; at + 8 <= s->VirtualAddress + s->Misc.VirtualSize && at + 8 <= g_image_size; at += 8) {
      uint64_t v;
      std::memcpy(&v, g_image + at, 8);
      if (v >= from && v < from + size) {
        v = v - from + to;
        std::memcpy(g_image + at, &v, 8);
        ++moved;
      }
    }
  }
  std::printf("  (moved %zu pointers of the copy to where it is in memory)\n", moved);
}

// A copy taken while this plugin was loaded has the loader's 5-byte jump of its hook at the start of the OperateFn 30
// routine (the game's "push rbx / sub rsp,40h" begins 40 53 48 83 EC, the rest is left). The plugin looks for that
// routine before it hooks it, so the game's 5 bytes are put back for the search.
void unhook_copy() {
  static const uint8_t game[5] = {0x40, 0x53, 0x48, 0x83, 0xEC};
  static const uint8_t rest[8] = {0x40, 0x48, 0x8B, 0xD9, 0x48, 0x8B, 0x49, 0x08};
  constexpr size_t at = 0x58DF00;
  if (g_image_size > at + 16 && g_image[at] == 0xE9 && std::memcmp(g_image + at + 5, rest, sizeof(rest)) == 0) {
    std::memcpy(g_image + at, game, sizeof(game));
    std::printf("  (the copy has a hook's jump at +0x58DF00 - it was taken with the plugin loaded: the game's 5 bytes are put back)\n");
  }
}

uintptr_t rva(const void* p) { return reinterpret_cast<uintptr_t>(p) - reinterpret_cast<uintptr_t>(g_image); }

void part1() {
  std::printf("part 1: the search on the image copy (%zu bytes)\n", g_image_size);
  const uintptr_t base = reinterpret_cast<uintptr_t>(g_image);
  const char* missing = nullptr;
  const bool found = locate(base, &missing);
  check(found, "everything is found on the image copy");
  if (!found) {
    std::printf("  not found: %s\n", missing ? missing : "?");
    return;
  }
  struct {
    const void* p;
    uintptr_t expected;
    const char* what;
  } places[] = {
      {g_game.operate, 0x58DF00, "OperateFn 30 routine"},
      {g_game.cow_portal, 0x5DA2A0, "cube cow portal routine"},
      {g_game.dispatch, 0x592C40, "operate dispatcher"},
      {g_game.operate_table, 0x23A51C0, "operate table"},
      {g_game.cube_table, 0x1D3BFC0, "transmute output table"},
      {g_game.cube_stub, 0x52A9D0, "cow portal output stub"},
      {reinterpret_cast<const void*>(g_game.mode), 0x34AB60, "unit mode"},
      {reinterpret_cast<const void*>(g_game.flag_get), 0x514FD0, "game flag read"},
      {reinterpret_cast<const void*>(g_game.flag_set), 0x5181C0, "game flag set"},
      {reinterpret_cast<const void*>(g_game.quest_state), 0x325C50, "quest state"},
      {reinterpret_cast<const void*>(g_game.player_data), 0x34B240, "player data"},
      {reinterpret_cast<const void*>(g_game.unit_room), 0x34B440, "unit room"},
      {reinterpret_cast<const void*>(g_game.room_level), 0x2EFC10, "room level"},
      {reinterpret_cast<const void*>(g_game.unit_square), 0x34A040, "unit square"},
      {reinterpret_cast<const void*>(g_game.find_spot), 0x517F90, "search for a place"},
      {reinterpret_cast<const void*>(g_game.create_portal), 0x432CE0, "portal routine"},
      {g_game.uber_portal, 0x5DA430, "Uber Tristram portal routine"},
      {reinterpret_cast<const void*>(g_game.set_level), 0x34E9D0, "setter of a portal's destination level"},
      {g_game.partner_lookup, 0x490070, "portal partner lookup"},
      {reinterpret_cast<const void*>(g_game.get_level), 0x34AD40, "reader of a portal's destination level"},
  };
  check(g_naming_missing == nullptr, "what the portal's name needs is found");
  for (const auto& p : places) {
    char what[120];
    std::snprintf(what, sizeof(what), "%s at +0x%llX (found +0x%llX)", p.what, static_cast<unsigned long long>(p.expected),
                  static_cast<unsigned long long>(rva(p.p)));
    check(rva(p.p) == p.expected, what);
  }
  // The entry shown to the loader: whole instructions, no relative one.
  static const uint8_t entry[kOperateEntry] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0xD9, 0x48, 0x8B, 0x49, 0x08};
  check(std::memcmp(g_game.operate, entry, sizeof(entry)) == 0, "the hook's entry bytes are push rbx / sub rsp,40h / mov rbx,rcx / mov rcx,[rcx+8]");

  // Damaged copies: one byte (or one pointer) changed at a time; each must be refused.
  struct Damage {
    uintptr_t at;
    int size;  // 1: a byte (xor 0x01); 8: a pointer (+8)
    const char* what;
  } damages[] = {
      {0x5DA2A0 + 0x13, 1, "the cube routine's quest 4"},
      {0x5DA2A0 + 0x1A, 1, "the cube routine's flag 11"},
      {0x5DA2A0 + 0x2E, 1, "the cube routine's classic table set 1"},
      {0x5DA2A0 + 0x4B, 1, "the cube routine's quest 26"},
      {0x5DA2A0 + 0x7C, 1, "the cube routine's quest 40"},
      {0x5DA2A0 + 0xA8, 1, "the cube routine's level 1"},
      {0x5DA2A0 + 0xF9, 1, "the cube routine's mask 0x400"},
      {0x5DA2A0 + 0x133, 1, "the cube routine's object 60"},
      {0x5DA2A0 + 0x140, 1, "the cube routine's level 39"},
      {0x5DA2A0 + 0x14C, 1, "the cube routine's call of the portal routine (its target)"},
      {0x5DA2A0 + 0x15F, 1, "the cube routine's call of the flag setter (its target)"},
      {0x58DF00 + 0x00, 1, "the OperateFn 30 routine's entry"},
      {0x58DF00 + 0x37, 1, "the OperateFn 30 routine's second damage pass"},
      {0x592C40 + 0x30, 1, "the dispatcher's bound 0x4B"},
      {0x592C40 + 0x36, 1, "the dispatcher's table address"},
      {0x592C40 + 0x59, 1, "the dispatcher's unit room call"},
      {0x23A51C0 + 8 * 30, 8, "the operate table's entry 30"},
      {0x1D3BFC0 + 8, 8, "the transmute's Cow Portal entry"},
      {0x52A9D0, 1, "the Cow Portal output's jump"},
      {0x52A9D1, 1, "the Cow Portal output's jump target"},
      {0x526D3C + 0x04, 1, "the transmute's output type byte offset"},
      {0x526D3C + 0x11, 1, "the transmute's image base lea"},
      {0x432CE0 + 0x8E, 1, "the portal routine's level 39"},
      {0x432CE0 + 0xA4, 1, "the portal routine's object 60"},
      {0x517F90 + 0x03, 1, "the search's entry"},
      {0x514FD0 + 0x12, 1, "the game flag read's quest record offset"},
      {0x514FD0 + 0x4E, 1, "the game flag read's jump to the quest state"},
      {0x5181C0 + 0x12, 1, "the game flag setter's quest record offset"},
  };
  for (const Damage& d : damages) {
    uint8_t saved[8];
    std::memcpy(saved, g_image + d.at, d.size);
    if (d.size == 1) {
      g_image[d.at] ^= 0x01;
    } else {
      uint64_t v;
      std::memcpy(&v, g_image + d.at, 8);
      v += 8;
      std::memcpy(g_image + d.at, &v, 8);
    }
    const char* why = nullptr;
    const bool ok = locate(base, &why);
    char what[200];
    std::snprintf(what, sizeof(what), "damaged %s (+0x%llX): refused (%s)", d.what, static_cast<unsigned long long>(d.at), why ? why : "-");
    check(!ok && why, what);
    std::memcpy(g_image + d.at, saved, d.size);
  }
  check(locate(base, &missing), "the undamaged copy is found again");

  // Damaged in a place only the portal's name relies on: everything else is found, the name is left out.
  const Damage naming_damages[] = {
      {0x5DA430 + 0x33, 1, "the Uber Tristram routine's level 0x6D (Harrogath)"},
      {0x5DA430 + 0xE2, 1, "the Uber Tristram routine's object 60"},
      {0x5DA430 + 0xF6, 1, "the Uber Tristram routine's level 136 for the portal routine"},
      {0x5DA430 + 0x112, 1, "the Uber Tristram routine's level 136 for the setter"},
      {0x5DA430 + 0x19, 1, "the Uber Tristram routine's call of the unit's room (its target)"},
      {0x5DA430 + 0xAA, 1, "the Uber Tristram routine's call of the search (its target)"},
      {0x5DA430 + 0xFF, 1, "the Uber Tristram routine's call of the portal routine (its target)"},
      {0x5DA430 + 0x114, 1, "the Uber Tristram routine's call of the setter (its target)"},
      {0x34E9D0 + 0x0C, 1, "the setter's byte argument"},
      {0x34E9D0 + 0x2A, 1, "the setter's object type check"},
      {0x490070 + 0x3A, 1, "the partner lookup's call of the reader (its target)"},
      {0x490070 + 0x46, 1, "the partner lookup's 16-bit use of the level"},
      {0x490070 + 0x49, 1, "the partner lookup's level-to-act call (its target)"},
      {0x34AD40 + 0x23, 1, "the reader's object type check"},
      {0x432CE0 + 0xD1, 1, "the portal routine's level-to-act call (its target)"},
  };
  for (const Damage& d : naming_damages) {
    g_image[d.at] ^= 0x01;
    const char* why = nullptr;
    const bool ok = locate(base, &why);
    char what[240];
    std::snprintf(what, sizeof(what), "damaged %s (+0x%llX): the rest is found, the name is left out (%s)", d.what,
                  static_cast<unsigned long long>(d.at), g_naming_missing ? g_naming_missing : "-");
    check(ok && !why && g_game.create_portal && g_game.operate == g_image + 0x58DF00 && g_naming_missing && !g_game.set_level &&
              !g_game.get_level && !g_game.uber_portal && !g_game.partner_lookup,
          what);
    g_image[d.at] ^= 0x01;
  }
  check(locate(base, &missing) && g_naming_missing == nullptr && g_game.set_level && g_game.get_level,
        "the undamaged copy gives the portal's name again");
}

// --- part 2: a made-up game --------------------------------------------------------------------------------------------
struct FakeRoom {
  uint8_t pad[0x18];
  int32_t level;
  uint8_t pad2[0x24];
};
struct FakePath {
  void* room;
  uint8_t pad[8];
  int32_t x, y;
  uint8_t pad2[8];
};
struct FakeUnit {
  uint32_t type, cls, id, mode;
  void* data;
  uint8_t pad[0x38 - 0x18];
  FakePath* path;
};
static_assert(offsetof(FakeUnit, path) == kUnitPath && offsetof(FakeUnit, data) == kUnitData && offsetof(FakeUnit, mode) == 0x0C);
struct FakeRecord {
  void* buffer;
  bool done[64];
};
struct FakePlayerData {
  char name[0x40];
  FakeRecord* quests[3];
};
static_assert(offsetof(FakePlayerData, quests) == kPlayerQuests);
struct FakeQuests {
  uint8_t pad[0x0C];
  int32_t ready;
  void* flags;
};
static_assert(offsetof(FakeQuests, ready) == kQuestsReady && offsetof(FakeQuests, flags) == kQuestsFlags);
struct FakeOp {
  void* game;
  void* object;
  void* unit;
  void* region;
  int32_t cls;
  int32_t pad;
};
static_assert(offsetof(FakeOp, cls) == kOpClass && sizeof(FakeOp) == kOpSize);

alignas(16) uint8_t g_fake_game[0x2200];
FakeQuests g_fake_quests;
bool g_game_flag = false;
int g_flag_reads = 0, g_flag_sets = 0, g_spot_calls = 0, g_create_calls = 0, g_original_calls = 0, g_player_data_misuse = 0;
bool g_spot_fails = false, g_create_fails = false;
struct CreateArgs {
  void* game;
  void* unit;
  void* room;
  int32_t x, y, level, object, exact, anywhere;
  bool out;
} g_create;
struct SpotArgs {
  void* game;
  void* room;
  int32_t x, y, size, mask, step, radius;
} g_spot;
FakePath g_portal_path;
FakeUnit g_portal;
// The portal's destination level (its name), as the game's setter and reader keep it; and the order of events.
alignas(16) uint8_t g_portal_data[kObjectData];
uint32_t g_portal_level = 0;
int g_set_calls = 0, g_get_calls = 0, g_event = 0, g_set_at = 0, g_flag_at = 0;
int32_t g_set_value = -1;
void* g_set_unit = nullptr;
bool g_set_ignored = false, g_create_no_out = false, g_portal_no_data = false;

int32_t __fastcall fake_mode(void* unit) { return static_cast<int32_t>(static_cast<FakeUnit*>(unit)->mode); }
int32_t __fastcall fake_flag_get(void* game, int32_t quest, int32_t flag) {
  ++g_flag_reads;
  return game == g_fake_game && quest == 4 && flag == 11 && g_game_flag;
}
void __fastcall fake_flag_set(void* game, int32_t quest, int32_t flag) {
  ++g_flag_sets;
  g_flag_at = ++g_event;
  if (game == g_fake_game && quest == 4 && flag == 11) g_game_flag = true;
}
int32_t __fastcall fake_quest_state(void* record, int32_t quest, int32_t flag) {
  return flag == 0 && quest >= 0 && quest < 64 && static_cast<FakeRecord*>(record)->done[quest];
}
void* __fastcall fake_player_data(void* unit) {
  if (static_cast<FakeUnit*>(unit)->type != 0) ++g_player_data_misuse;
  return static_cast<FakeUnit*>(unit)->data;
}
void* __fastcall fake_unit_room(void* unit) { return static_cast<FakeUnit*>(unit)->path->room; }
int32_t __fastcall fake_room_level(void* room) { return room ? static_cast<FakeRoom*>(room)->level : 0; }
void __fastcall fake_unit_square(void* unit, Square* out) {
  out->x = static_cast<FakeUnit*>(unit)->path->x;
  out->y = static_cast<FakeUnit*>(unit)->path->y;
}
void __fastcall fake_find_spot(void* game, void* room, Square* square, int32_t size, int32_t mask, void** out_room, int32_t step, int32_t radius) {
  ++g_spot_calls;
  g_spot = {game, room, square->x, square->y, size, mask, step, radius};
  if (g_spot_fails) {
    *out_room = nullptr;
    return;
  }
  square->x += 5;
  square->y -= 1;
  *out_room = room;
}
int32_t __fastcall fake_create_portal(void* game, void* unit, void* room, int32_t x, int32_t y, int32_t level, void** out, int32_t object,
                                      int32_t exact, int32_t anywhere) {
  ++g_create_calls;
  g_create = {game, unit, room, x, y, level, object, exact, anywhere, out != nullptr};
  if (out) *out = nullptr;
  if (g_create_fails) return 0;
  g_portal_path = FakePath{room, {}, x + 1, y, {}};
  g_portal = FakeUnit{2, static_cast<uint32_t>(object), 77, 1, g_portal_no_data ? nullptr : g_portal_data, {}, &g_portal_path};
  g_portal_level = 4;  // what the game's init gives a red portal standing in Tristram
  if (out && !g_create_no_out) *out = &g_portal;
  return 1;
}
void __fastcall fake_set_level(void* object, int32_t level) {
  ++g_set_calls;
  g_set_at = ++g_event;
  g_set_unit = object;
  g_set_value = level;
  if (object == &g_portal && !g_set_ignored) g_portal_level = static_cast<uint8_t>(level);
}
uint32_t __fastcall fake_get_level(void* object) {
  ++g_get_calls;
  return object == &g_portal ? g_portal_level : 0xFFFFu;
}
// The game's routine of OperateFn 30 as it behaves: once, from the first mode.
int32_t __fastcall fake_original(void* op, void*) {
  ++g_original_calls;
  if (!op) return 0;
  auto* object = static_cast<FakeUnit*>(static_cast<FakeOp*>(op)->object);
  if (!object || object->mode != 0) return 0;
  object->mode = 1;
  return 1;
}

void install_fakes() {
  g_game.mode = fake_mode;
  g_game.flag_get = fake_flag_get;
  g_game.flag_set = fake_flag_set;
  g_game.quest_state = fake_quest_state;
  g_game.player_data = fake_player_data;
  g_game.unit_room = fake_unit_room;
  g_game.room_level = fake_room_level;
  g_game.unit_square = fake_unit_square;
  g_game.find_spot = fake_find_spot;
  g_game.create_portal = fake_create_portal;
  g_game.set_level = fake_set_level;
  g_game.get_level = fake_get_level;
  g_naming_missing = nullptr;
  g_original = fake_original;
  g_bound = 1;
  g_enabled = true;
}

FakeRoom g_tristram_room, g_town_room, g_act3_room;
FakePath g_cow_path, g_player_path;
FakeUnit g_cow, g_player, g_monster;
FakePlayerData g_player_data;
FakeRecord g_normal, g_nightmare, g_hell;

void new_game(uint8_t difficulty, uint8_t tables) {
  std::memset(g_fake_game, 0, sizeof(g_fake_game));
  g_fake_game[kGameDifficulty] = difficulty;
  g_fake_game[kGameTables] = tables;
  g_fake_quests = FakeQuests{};
  g_fake_quests.ready = 1;
  g_fake_quests.flags = &g_fake_quests;  // anything not null
  void* q = &g_fake_quests;
  std::memcpy(g_fake_game + kGameQuests, &q, 8);
  g_game_flag = false;
  g_tristram_room = FakeRoom{};
  g_tristram_room.level = 38;
  g_town_room = FakeRoom{};
  g_town_room.level = 1;
  g_act3_room = FakeRoom{};
  g_act3_room.level = 78;
  g_cow_path = FakePath{&g_tristram_room, {}, 25100, 5100, {}};
  g_cow = FakeUnit{2, 250, 4242, 0, nullptr, {}, &g_cow_path};
  g_player_path = FakePath{&g_tristram_room, {}, 25098, 5101, {}};
  g_player_data = FakePlayerData{};
  std::strcpy(g_player_data.name, "Rokayas");
  g_normal = FakeRecord{&g_normal, {}};
  g_nightmare = FakeRecord{&g_nightmare, {}};
  g_hell = FakeRecord{&g_hell, {}};
  g_player_data.quests[0] = &g_normal;
  g_player_data.quests[1] = &g_nightmare;
  g_player_data.quests[2] = &g_hell;
  g_player = FakeUnit{0, 4, 1, 0, &g_player_data, {}, &g_player_path};
  g_monster = FakeUnit{1, 300, 9, 0, nullptr, {}, &g_player_path};
  g_flag_reads = g_flag_sets = g_spot_calls = g_create_calls = g_original_calls = g_player_data_misuse = 0;
  g_spot_fails = g_create_fails = false;
  g_create = CreateArgs{};
  g_spot = SpotArgs{};
  std::memset(g_portal_data, 0, sizeof(g_portal_data));
  g_portal_level = 0;
  g_set_calls = g_get_calls = g_event = g_set_at = g_flag_at = 0;
  g_set_value = -1;
  g_set_unit = nullptr;
  g_set_ignored = g_create_no_out = g_portal_no_data = false;
  g_log.clear();
}

int32_t click(void* object, void* unit, int32_t cls) {
  FakeOp op{g_fake_game, object, unit, nullptr, cls, 0};
  return on_operate(&op, nullptr);
}

void part2() {
  std::printf("part 2: the decisions on a made-up game\n");
  install_fakes();

  // 1. Expansion game, Normal, Baal done: one portal with the cube's arguments, near the cow, the game's flag set.
  new_game(0, 0);
  g_normal.done[40] = true;
  int32_t r = click(&g_cow, &g_player, 250);
  check(r == 1 && g_original_calls == 1, "1: the game's routine runs and its result (1) is returned");
  check(g_cow.mode == 1, "1: the cow exploded (the game's routine)");
  check(g_spot_calls == 1 && g_spot.game == g_fake_game && g_spot.room == &g_tristram_room && g_spot.x == 25100 && g_spot.y == 5100 &&
            g_spot.size == 3 && g_spot.mask == 0x400 && g_spot.step == 4 && g_spot.radius == 100,
        "1: the cube's search for a place, from the cow's square in the cow's room, size 3, mask 0x400, 4, 100");
  check(g_create_calls == 1 && g_create.game == g_fake_game && g_create.unit == &g_player && g_create.room == &g_tristram_room &&
            g_create.x == 25105 && g_create.y == 5099 && g_create.level == 39 && g_create.object == 60 && g_create.exact == 0 &&
            g_create.anywhere == 0 && g_create.out,
        "1: the cube's portal routine call: the player, the place found, level 39, object 60, 0, 0");
  check(g_flag_sets == 1 && g_game_flag, "1: the game's flag (quest 4 flag 11) is set after the portal opened");
  check(g_player_data_misuse == 0, "1: the player's data asked of a player only");
  check(logged("PORTAL OPENED") && logged("'Rokayas' (Barbarian, class 4, unit id 1)") && logged("object id 77 (class 60) at 25106,5099") &&
            logged("6 squares from the cow") && logged("Normal, expansion game"),
        "1: the log says who, where, which portal");
  check(g_set_calls == 1 && g_set_unit == &g_portal && g_set_value == 39 && g_portal_level == 39,
        "1: the new portal is given level 39 (the Moo Moo Farm) with the game's setter, once");
  check(g_set_at > 0 && g_set_at < g_flag_at, "1: it is named right after the portal routine, before the game's flag is set");
  check(g_get_calls == 2, "1: its level is read before and after");
  check(logged("portal object id 77 named for the Cow Level") && logged("was 4 (Stony Field") && logged("is now 39 (Moo Moo Farm)"),
        "1: one log line says which name the portal was given");
  {
    int lines = 0;
    for (const auto& line : g_log)
      if (line.find("named for the Cow Level") != std::string::npos || line.find("keeps the name") != std::string::npos) ++lines;
    check(lines == 1, "1: exactly one line about the portal's name");
  }

  // 2. The same cow clicked again (by anyone): the game's routine does nothing, nor does the plugin.
  g_log.clear();
  g_create_calls = g_spot_calls = g_flag_sets = g_set_calls = 0;
  r = click(&g_cow, &g_player, 250);
  check(r == 0 && g_create_calls == 0 && g_spot_calls == 0 && g_flag_sets == 0 && g_set_calls == 0, "2: a second click: no second portal");
  check(logged("did not explode now (it is in mode 1"), "2: the log says the cow did not explode now");

  // 3. Another cow (say after the area was reloaded) in the same game: the game's flag refuses it.
  g_log.clear();
  g_cow.mode = 0;
  r = click(&g_cow, &g_player, 250);
  check(r == 1 && g_create_calls == 0 && g_spot_calls == 0, "3: one cow portal per game: refused when the game's flag is set");
  check(logged("already opened in this game"), "3: the log says why");

  // 4. Classic game (table set 1): quest 26 is what counts.
  new_game(0, 1);
  g_normal.done[40] = true;
  r = click(&g_cow, &g_player, 250);
  check(r == 1 && g_create_calls == 0 && !g_game_flag && logged("Terror's End"), "4: classic, only Baal done: refused (Diablo needed)");
  new_game(0, 1);
  g_normal.done[26] = true;
  r = click(&g_cow, &g_player, 250);
  check(g_create_calls == 1 && g_game_flag && logged("classic game"), "4: classic, Diablo done: portal");
  new_game(0, 0);
  g_normal.done[26] = true;
  r = click(&g_cow, &g_player, 250);
  check(g_create_calls == 0 && logged("Eve of Destruction"), "4: expansion, only Diablo done: refused (Baal needed)");
  new_game(0, 2);
  g_normal.done[40] = true;
  r = click(&g_cow, &g_player, 250);
  check(g_create_calls == 1, "4: table set 2 counts as the cube counts it (not 1: Baal)");

  // 5. The difficulty's own record.
  new_game(1, 0);
  g_normal.done[40] = true;
  r = click(&g_cow, &g_player, 250);
  check(g_create_calls == 0 && logged("Nightmare"), "5: Nightmare game, Baal done only in Normal: refused");
  new_game(2, 0);
  g_hell.done[40] = true;
  r = click(&g_cow, &g_player, 250);
  check(g_create_calls == 1 && logged("Hell"), "5: Hell game, Baal done in Hell: portal");

  // 6. Not Tristram: nothing, not even the game's flag is read.
  new_game(0, 0);
  g_normal.done[40] = true;
  g_cow_path.room = &g_act3_room;
  r = click(&g_cow, &g_player, 250);
  check(r == 1 && g_create_calls == 0 && g_flag_reads == 0 && g_set_calls == 0 && logged("level 78 (not Tristram"), "6: a cow in act 3: nothing");

  // 7. The exploding chest (same routine, object 454): nothing, not a line.
  new_game(0, 0);
  g_normal.done[40] = true;
  FakeUnit chest{2, 454, 5, 0, nullptr, {}, &g_cow_path};
  r = click(&chest, &g_player, 454);
  check(r == 1 && chest.mode == 1 && g_create_calls == 0 && g_log.empty(), "7: the exploding chest: only the game's routine, no log");

  // 8. Set off by a monster.
  new_game(0, 0);
  g_normal.done[40] = true;
  r = click(&g_cow, &g_monster, 250);
  check(r == 1 && g_create_calls == 0 && g_player_data_misuse == 0 && logged("not a player (type 1)"), "8: a monster: no portal");
  new_game(0, 0);
  r = click(&g_cow, nullptr, 250);
  check(r == 1 && g_create_calls == 0 && logged("not a player (type -1)"), "8: no unit: no portal");

  // 9. No place found / the portal routine refuses: the game's flag stays clear.
  new_game(0, 0);
  g_normal.done[40] = true;
  g_spot_fails = true;
  r = click(&g_cow, &g_player, 250);
  check(g_create_calls == 0 && !g_game_flag && logged("found no place"), "9: no place: no portal, flag clear");
  new_game(0, 0);
  g_normal.done[40] = true;
  g_create_fails = true;
  r = click(&g_cow, &g_player, 250);
  check(g_create_calls == 1 && !g_game_flag && g_flag_sets == 0 && g_set_calls == 0 && g_get_calls == 0 && logged("returned 0"),
        "9: the portal routine refuses: flag clear, nothing named");

  // 10. Switched off, not bound, unloaded: only the game's routine.
  new_game(0, 0);
  g_normal.done[40] = true;
  g_enabled = false;
  r = click(&g_cow, &g_player, 250);
  check(r == 1 && g_original_calls == 1 && g_create_calls == 0 && g_log.empty(), "10: enabled = false: only the game's routine");
  g_enabled = true;
  for (int state : {0, -1, -2, 2}) {
    new_game(0, 0);
    g_normal.done[40] = true;
    g_bound = state;
    r = click(&g_cow, &g_player, 250);
    check(r == 1 && g_original_calls == 1 && g_create_calls == 0 && g_log.empty(), "10: not bound / refused / off / unloaded: only the game's routine");
  }
  g_bound = 1;

  // 11. What cannot be read is not used.
  new_game(0, 0);
  g_normal.done[40] = true;
  g_fake_quests.ready = 0;
  r = click(&g_cow, &g_player, 250);
  check(g_create_calls == 0 && g_flag_reads == 0 && logged("quest record could not be read"), "11: the game's quest record not ready: refused before the game's flag is read");
  new_game(0, 0);
  g_normal.done[40] = true;
  g_player.data = nullptr;
  r = click(&g_cow, &g_player, 250);
  check(g_create_calls == 0 && logged("player's data could not be read"), "11: no player data: refused");
  new_game(0, 0);
  g_normal.done[40] = true;
  g_player_data.quests[0] = nullptr;
  r = click(&g_cow, &g_player, 250);
  check(g_create_calls == 0 && logged("quest record for this difficulty"), "11: no quest record for the difficulty: refused");
  new_game(0, 0);
  g_normal.done[40] = true;
  g_cow_path.room = nullptr;
  r = click(&g_cow, &g_player, 250);
  check(r == 1 && g_create_calls == 0 && logged("could not be read"), "11: the cow's room not readable: nothing");
  new_game(0, 0);
  g_normal.done[40] = true;
  g_cow.path = nullptr;
  r = click(&g_cow, &g_player, 250);
  check(r == 1 && g_create_calls == 0, "11: the cow's position not readable: nothing");
  new_game(0, 0);
  r = on_operate(nullptr, nullptr);
  check(r == 0 && g_original_calls == 1 && g_create_calls == 0, "11: no argument block: only the game's routine");
  new_game(0, 0);
  g_normal.done[40] = true;
  FakeUnit not_object = g_cow;
  not_object.type = 1;
  r = click(&not_object, &g_player, 250);
  check(g_create_calls == 0 && g_log.empty(), "11: class 250 but not an object: nothing");

  // 12. While the plugin is in the middle of a portal (it cannot be, the game's routines do not operate objects - but
  //     should it): no second one.
  new_game(0, 0);
  g_normal.done[40] = true;
  g_busy = 1;
  r = click(&g_cow, &g_player, 250);
  check(r == 1 && g_create_calls == 0, "12: busy: the game's routine only");
  g_busy = 0;

  // 13. Two players in one frame: the first opens it; the second finds the cow exploded (and the flag set).
  new_game(0, 0);
  g_normal.done[40] = true;
  FakePlayerData friend_data = g_player_data;
  std::strcpy(friend_data.name, "Friend");
  FakeUnit friend_unit{0, 1, 2, 0, &friend_data, {}, &g_player_path};
  click(&g_cow, &friend_unit, 250);
  click(&g_cow, &g_player, 250);
  check(g_create_calls == 1 && g_create.unit == &friend_unit && logged("'Friend' (Sorceress, class 1, unit id 2)"),
        "13: two players: one portal, for the one who set it off");

  // 14. A name that is not a plain ended name is left out.
  new_game(0, 0);
  g_normal.done[40] = true;
  std::memset(g_player_data.name, 'A', 16);
  click(&g_cow, &g_player, 250);
  check(logged("player (Barbarian, class 4, unit id 1)"), "14: no ended name: the player without a name");

  // 15. What the name needs was not found at start: the portal opens as in 0.1.0 and keeps the game's name.
  new_game(0, 0);
  g_normal.done[40] = true;
  g_game.set_level = nullptr;
  g_game.get_level = nullptr;
  g_naming_missing = "the game's Uber Tristram portal routine";
  r = click(&g_cow, &g_player, 250);
  check(r == 1 && g_create_calls == 1 && g_game_flag && g_set_calls == 0 && g_get_calls == 0 && logged("PORTAL OPENED") &&
            logged("portal object id 77 keeps the name the game gives a red portal in Tristram (Stony Field)") &&
            logged("not found at start (the game's Uber Tristram portal routine)"),
        "15: no setter found: the portal opens, is not named, and the log says so");
  g_game.set_level = fake_set_level;
  g_game.get_level = fake_get_level;
  g_naming_missing = nullptr;

  // 16. The setter does not take: the portal is open all the same; a warning says what it reads.
  new_game(0, 0);
  g_normal.done[40] = true;
  g_set_ignored = true;
  r = click(&g_cow, &g_player, 250);
  check(g_create_calls == 1 && g_game_flag && g_set_calls == 1 && logged("W Cow click #") && logged("reads level 4 (Stony Field) afterwards"),
        "16: the level does not change: the portal stays open, a warning says what it reads");

  // 17. The new portal cannot be read (no unit given back, or no object data): it is not named, the rest as in 0.1.0.
  new_game(0, 0);
  g_normal.done[40] = true;
  g_create_no_out = true;
  r = click(&g_cow, &g_player, 250);
  check(g_create_calls == 1 && g_game_flag && g_set_calls == 0 && g_get_calls == 0 && logged("could not be read as a red portal object"),
        "17: no portal unit given back: not named, the flag set as before");
  new_game(0, 0);
  g_normal.done[40] = true;
  g_portal_no_data = true;
  r = click(&g_cow, &g_player, 250);
  check(g_create_calls == 1 && g_game_flag && g_set_calls == 0 && logged("could not be read as a red portal object"),
        "17: a portal without object data: not named");
}

// --- part 3: the settings ----------------------------------------------------------------------------------------------
void part3() {
  std::printf("part 3: the settings file\n");
  struct {
    const char* text;
    int result;
    bool enabled;
  } cases[] = {
      {kDefaultToml, 0, true},
      {"enabled = false\n", 0, false},
      {"enabled=false", 0, false},
      {"  enabled = true   # on\r\n", 0, true},
      {"enabled = false # off\n", 0, false},
      {"# enabled = false\n", 1, true},
      {"", 1, true},
      {"enabled = yes\n", 2, true},
      {"enabled = falsey\n", 2, true},
      {"enabled = true x\n", 2, true},
      {"enabledx = false\n", 1, true},
      {"[convenient-cows]\nenabled = false\n", 0, false},
  };
  for (const auto& c : cases) {
    bool enabled = true;
    const int r = parse_enabled(c.text, &enabled);
    char what[160];
    std::snprintf(what, sizeof(what), "settings \"%.40s\": result %d (expected %d), enabled %d (expected %d)", c.text, r, c.result, enabled, c.enabled);
    check(r == c.result && (r == 2 || enabled == c.enabled), what);
  }
}

}  // namespace

int main(int argc, char** argv) {
  g_test_log = sink;
  if (argc > 1) {
    HANDLE file = CreateFileA(argv[1], GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    LARGE_INTEGER size{};
    if (file == INVALID_HANDLE_VALUE || !GetFileSizeEx(file, &size)) {
      std::printf("cannot open %s\n", argv[1]);
      return 2;
    }
    g_image_size = static_cast<size_t>(size.QuadPart);
    g_image = static_cast<uint8_t*>(VirtualAlloc(nullptr, g_image_size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    DWORD got = 0;
    size_t done = 0;
    while (g_image && done < g_image_size) {
      const DWORD chunk = static_cast<DWORD>(g_image_size - done > (1u << 30) ? (1u << 30) : g_image_size - done);
      if (!ReadFile(file, g_image + done, chunk, &got, nullptr) || !got) break;
      done += got;
    }
    CloseHandle(file);
    if (!g_image || done != g_image_size) {
      std::printf("cannot read %s\n", argv[1]);
      return 2;
    }
    rebase_pointers();
    unhook_copy();
    part1();
  } else {
    std::printf("part 1 skipped (no image copy given)\n");
  }
  part2();
  part3();
  std::printf("%d passed, %d failed\n", g_passed, g_failed);
  return g_failed ? 1 : 0;
}
