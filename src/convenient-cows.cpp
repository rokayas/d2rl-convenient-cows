// Convenient Cows - a D2RLoader plugin.
//
// When a player clicks the exploding cow in Tristram and it explodes as it always does, the red portal to the Secret
// Cow Level (the Moo Moo Farm) also opens in Tristram, next to the cow - if the cube recipe (Wirt's Leg + Tome of Town
// Portal) would have opened it for that player. The cube recipe itself is untouched.
//
// How the game has it (read from its code, build 3.4.95041 under D2RLoader 1.4.0-beta; offsets are from the game's
// image base):
//   - The cube's "Cow Portal" output (cubemain output type 1) is run through the transmute's table of special outputs
//     (+0x1D3BFC0, entry 1 = a jump at +0x52A9D0) by the routine at +0x5DA2A0, given the game and the player. It
//       1. refuses when the game's own quest record has quest 4, flag 11 set ("a cow portal was opened in this game";
//          read with +0x514FD0, set with +0x5181C0);
//       2. refuses unless the player has completed (flag 0) quest 26 (Terror's End, Diablo) on the game's difficulty
//          when the game uses table set 1 (classic), otherwise quest 40 (Eve of Destruction, Baal) - read with the
//          quest-state routine +0x325C50 on the player's record for that difficulty. These are the Moo Moo Farm's
//          QuestFlag / QuestFlagEx in levels.txt;
//       3. refuses unless the player stands in level 1 (the Rogue Encampment);
//       4. looks for a place from the player's square outward (+0x517F90: a 7x7 area with no object in it, up to 100
//          squares away), and there calls the game's portal routine +0x432CE0 with destination level 39 (Moo Moo Farm)
//          and object 60 (the red permanent portal). That routine finds a walkable 3x3 spot there, makes the red portal,
//          makes the matching portal in the Moo Moo Farm (at that level's arrival spot) and links the two;
//       5. on success sets the game's flag of step 1; on failure plays the "I can't" sound to the player.
//     The recipe's other columns add nothing: "op" 28 is not one the game checks (the recipe matcher only checks ops
//     1-14), and there is no difficulty, class or ladder limit.
//   - Clicking an object runs its objects.txt OperateFn through the table at +0x23A51C0 (dispatcher +0x592C40). The
//     exploding cow (object 250) has OperateFn 30, the routine at +0x58DF00, which it shares with the exploding chest
//     (object 454). It does nothing (returns 0) unless the object is still in its first mode; otherwise it applies the
//     explosion's damage, switches the object to "operating" and returns 1. So a cow explodes once.
//   - The portal in the Moo Moo Farm leads to whatever portal it is linked to (the portal routine's partner), so a
//     portal made in Tristram makes the Moo Moo Farm's exit portal lead back to Tristram, next to the Tristram portal.
//
// What the plugin does: it hooks the OperateFn-30 routine through the loader. The game's routine always runs first and
// unchanged. Only when it has just exploded object 250, in level 38 (Tristram), set off by a player, does the plugin
// do what the cube's routine does, with the cube's own routines and arguments - steps 1, 2, 4 and 5 (without the
// sound) - with one difference: the search for a place starts at the cow's square, in the cow's room, instead of the
// player's in the Rogue Encampment. Step 3 (the Rogue Encampment) is the one rule left out, because the portal is
// meant for Tristram. Anything else - another object, another level, a cow that did not explode now, a monster, a
// game this PC does not run the server of (the routine is the server's; it never runs in a game this PC only joined) -
// is left as the game has it.
//
// The portal's name (0.1.1; read from the game's code under D2RLoader 1.4.1-beta):
//   - A red portal's hover name is the name of the level in its destination field: the client's hover text reads the
//     field (+0x34AD40) of an object whose objects.txt SubClass includes 4 (a portal) and shows that level's levels.txt
//     name, in the player's language (+0xC1882). The client takes the field from the object's packet: it is the server's.
//   - The server fills it when it makes a red portal (object 60, InitFn 12, +0x50EAE0), from a fixed list by the level
//     the portal stands in: in the Rogue Encampment it is level 39 (the cube's portal: "the Secret Cow Level"), in
//     Stony Field 38, in Tristram 4 ("Stony Field"), in Harrogath 121, and so on. CreatePortal leaves it as it is; the
//     partner it makes gets the level its source stands in (+0x435DD0), so the Moo Moo Farm's exit portal of a
//     Tristram portal is named "Tristram".
//   - Where the game wants another name it sets the field itself right after CreatePortal: its Uber Tristram portal
//     routine (+0x5DA430, cubemain output 3, in Harrogath) calls CreatePortal with level 136 and then the field's
//     setter (+0x34E9D0) with 136 on the new portal; the routine for the other Uber portals does the same.
//   The plugin does that too: right after its CreatePortal call it sets the new portal's field to 39 with the same
//   setter, so the Tristram portal carries the Cow Level's name like the cube's portal. Nothing else reads the field
//   differently for 39 than for 4: the red portal's operate routine needs a levels.txt row for it and refuses act 5 in
//   a classic game (39 and 4 are both act 1), and the partner lookup (+0x490070) takes the act of that level (the same
//   act). The partner and every other portal are left as the game makes them.
//
// Every routine used is found by its bytes in the running game and checked against the others: the cube's own call
// sites give the routines, the cube's table must lead to the cow routine found, and the operate table's entry 30 must
// be the routine hooked. If one thing is not as expected the plugin hooks nothing and says so in its log. What the
// portal's name needs (the Uber Tristram portal routine, whose calls must be the cube's routines and whose call after
// CreatePortal gives the setter; the partner lookup, whose call of GetActFromLevelId must be CreatePortal's and which
// gives the field's reader) is checked the same way; if that is not as expected the portal opens as in 0.1.0, keeps
// the name the game gives it, and the log says so.
#include <D2RLPlugin/api.h>

#include <windows.h>

#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

constexpr D2RL::PluginInfo kInfo{
    .infoSize = D2RL::PluginInfoSize,
    .abiVersion = D2RL_PLUGIN_ABI_VERSION,
    .id = "convenient-cows",
    .name = "Convenient Cows",
    .version = "0.1.1",
    .author = "rokayas",
    .description = "Clicking the exploding cow in Tristram also opens the Cow Level portal there, for whoever the cube recipe would open it for.",
    .flags = D2RL::PluginFlags::Server | D2RL::PluginFlags::NativeHooks,
};

// --- logging ---------------------------------------------------------------------------------------------------------
const D2RL::PluginContext* g_ctx = nullptr;

#ifdef CONVENIENT_COWS_TEST
void (*g_test_log)(bool warn, const char* text) = nullptr;
#endif

void logf(bool warn, const char* format, ...) {
  char text[2048];
  va_list args;
  va_start(args, format);
  std::vsnprintf(text, sizeof(text), format, args);
  va_end(args);
#ifdef CONVENIENT_COWS_TEST
  if (g_test_log) g_test_log(warn, text);
#endif
  if (!g_ctx) return;
  if (warn) g_ctx->LogWarn(text);
  else g_ctx->LogInfo(text);
}

// --- settings --------------------------------------------------------------------------------------------------------
constexpr char kDefaultToml[] =
    "# Convenient Cows - settings. They are read when the game starts.\n"
    "\n"
    "# true  = clicking the exploding cow in Tristram also opens the red Cow Level portal there, next to the cow, for a\n"
    "#         player the cube recipe (Wirt's Leg + Tome of Town Portal) would open it for. The cube works as before.\n"
    "# false = the plugin does nothing at all (nothing of the game is hooked).\n"
    "enabled = true\n";

std::atomic<bool> g_enabled{true};

// Reads "enabled = true|false" from the settings text. 0: read; 1: not in the text; 2: there but not understood.
int parse_enabled(const char* text, bool* enabled) {
  int found = 1;
  for (const char* line = text; line && *line;) {
    const char* end = std::strchr(line, '\n');
    const size_t length = end ? static_cast<size_t>(end - line) : std::strlen(line);
    const char* p = line;
    const char* const stop = line + length;
    while (p < stop && (*p == ' ' || *p == '\t')) ++p;
    if (stop - p >= 7 && std::strncmp(p, "enabled", 7) == 0) {
      p += 7;
      while (p < stop && (*p == ' ' || *p == '\t')) ++p;
      if (p < stop && *p == '=') {
        ++p;
        while (p < stop && (*p == ' ' || *p == '\t')) ++p;
        const char* value = p;
        while (p < stop && *p != ' ' && *p != '\t' && *p != '#' && *p != '\r') ++p;
        const size_t n = static_cast<size_t>(p - value);
        while (p < stop && (*p == ' ' || *p == '\t' || *p == '\r')) ++p;
        const bool rest_ok = p == stop || *p == '#';
        if (rest_ok && n == 4 && std::strncmp(value, "true", 4) == 0) {
          *enabled = true;
          found = 0;
        } else if (rest_ok && n == 5 && std::strncmp(value, "false", 5) == 0) {
          *enabled = false;
          found = 0;
        } else {
          found = 2;
        }
      }
    }
    line = end ? end + 1 : nullptr;
  }
  return found;
}

[[maybe_unused]] void load_config() {
  bool enabled = true;
  if (!g_ctx->EnsureConfig(kDefaultToml)) logf(true, "The settings file could not be written or found; the default (enabled = true) is used.");
  char text[4096];
  uint32_t needed = 0;
  if (!g_ctx->ReadConfig(text, sizeof(text) - 1, &needed)) {
    logf(true, "The settings file could not be read (it needs %u bytes); the default (enabled = true) is used.", needed);
  } else {
    text[sizeof(text) - 1] = 0;
    const int r = parse_enabled(text, &enabled);
    if (r == 1) logf(true, "The settings file has no \"enabled = true\" or \"enabled = false\" line; the default (enabled = true) is used.");
    if (r == 2) {
      enabled = true;
      logf(true, "Settings: \"enabled\" must be true or false; the default (enabled = true) is used.");
    }
  }
  g_enabled = enabled;
  logf(false, "Settings read: enabled = %s.", enabled ? "true" : "false");
}

// --- byte patterns and the game's image ------------------------------------------------------------------------------
struct Pattern {
  uint8_t byte[512];
  bool fixed[512];
  size_t size = 0;
};

Pattern parse(const char* text) {
  Pattern p;
  for (const char* c = text; *c && p.size < sizeof(p.byte);) {
    if (*c == ' ') {
      ++c;
      continue;
    }
    if (c[0] == '?') {
      p.byte[p.size] = 0;
      p.fixed[p.size++] = false;
    } else {
      const auto digit = [](char h) { return static_cast<uint8_t>(h <= '9' ? h - '0' : (h | 0x20) - 'a' + 10); };
      p.byte[p.size] = static_cast<uint8_t>(digit(c[0]) << 4 | digit(c[1]));
      p.fixed[p.size++] = true;
    }
    c += 2;
  }
  return p;
}

bool matches(const uint8_t* at, const Pattern& p) {
  for (size_t i = 0; i < p.size; ++i)
    if (p.fixed[i] && at[i] != p.byte[i]) return false;
  return true;
}

// Every place in [from, from + size) the pattern is at: how many, and the first two.
int find(const uint8_t* from, size_t size, const char* text, const uint8_t* first[2]) {
  const Pattern p = parse(text);
  int hits = 0;
  if (!p.size || size < p.size || !p.fixed[0]) return 0;
  const uint8_t* end = from + size - p.size;
  for (const uint8_t* at = from; at <= end; ++at) {
    at = static_cast<const uint8_t*>(std::memchr(at, p.byte[0], static_cast<size_t>(end - at) + 1));
    if (!at) break;
    if (!matches(at, p)) continue;
    if (hits < 2) first[hits] = at;
    ++hits;
  }
  return hits;
}

int32_t i32_at(const uint8_t* at) {
  int32_t v = 0;
  std::memcpy(&v, at, sizeof(v));
  return v;
}
// Where a `call rel32` / `jmp rel32` at `at` goes.
const uint8_t* target_of(const uint8_t* at) { return at + 5 + i32_at(at + 1); }
// Where a 7-byte RIP-relative `lea reg, [rip+disp32]` at `at` points.
const uint8_t* lea_of(const uint8_t* at) { return at + 7 + i32_at(at + 3); }

template <typename T>
T read(const void* base, size_t offset) {
  T v{};
  std::memcpy(&v, static_cast<const uint8_t*>(base) + offset, sizeof(v));
  return v;
}

struct Range {
  const uint8_t* from = nullptr;
  size_t size = 0;
  bool has(const void* q, size_t n = 1) const {
    const auto* p = static_cast<const uint8_t*>(q);
    return p >= from && n <= size && p <= from + size - n;
  }
};

// Whether every byte of [p, p + n) can be read now.
bool readable(const void* p, size_t n) {
  if (!p || !n) return false;
  const auto* at = static_cast<const uint8_t*>(p);
  const uint8_t* const end = at + n;
  if (end < at) return false;
  constexpr DWORD kRead = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
  while (at < end) {
    MEMORY_BASIC_INFORMATION info{};
    if (!VirtualQuery(at, &info, sizeof(info)) || info.State != MEM_COMMIT || (info.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0 ||
        (info.Protect & kRead) == 0)
      return false;
    at = static_cast<const uint8_t*>(info.BaseAddress) + info.RegionSize;
  }
  return true;
}

// The game's image and its code (".text"), when all of it can be read.
bool code_of(uintptr_t base, Range* image, Range* text) {
  if (!base || !readable(reinterpret_cast<const void*>(base), sizeof(IMAGE_DOS_HEADER))) return false;
  const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
  if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
  const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + static_cast<uintptr_t>(dos->e_lfanew));
  if (!readable(nt, sizeof(*nt)) || nt->Signature != IMAGE_NT_SIGNATURE) return false;
  if (!readable(IMAGE_FIRST_SECTION(nt), nt->FileHeader.NumberOfSections * sizeof(IMAGE_SECTION_HEADER))) return false;
  *image = Range{reinterpret_cast<const uint8_t*>(base), nt->OptionalHeader.SizeOfImage};
  const IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(nt);
  for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
    if (std::memcmp(section->Name, ".text\0\0", 8) != 0) continue;
    *text = Range{reinterpret_cast<const uint8_t*>(base) + section->VirtualAddress, section->Misc.VirtualSize};
    return image->has(text->from, text->size) && text->size >= 0x100000 && readable(text->from, text->size);
  }
  return false;
}

// --- what is looked for ----------------------------------------------------------------------------------------------
// The cube's cow portal routine, whole (0x18F bytes), every call's target left open. What it does is described at the
// top. Fixed in it: quest 4 / flag 11 (+0x12, +0x17), the table-set byte +0x106 compared with 1, the difficulty byte
// +0x104, the player's quest records at +0x40, quests 0x1A and 0x28, level 1, the search (size 3 at +0xE1, 0x400,
// 4, 100) and the portal (level 0x27, object 0x3C, the last two arguments 0).
constexpr const char* kCowPortal =
    "48 89 5C 24 08 55 56 57 48 83 EC 50 48 8B FA 48 8B D9 BA 04 00 00 00 44 8D 42 07 E8 ?? ?? ?? ?? 85 C0 0F 85 48 01 00 00 "
    "80 BB 06 01 00 00 01 75 31 48 8B CF E8 ?? ?? ?? ?? 0F B6 8B 04 01 00 00 45 33 C0 48 8B 4C C8 40 41 8D 50 1A E8 ?? ?? ?? "
    "?? 85 C0 75 35 80 BB 06 01 00 00 01 0F 84 0E 01 00 00 48 8B CF E8 ?? ?? ?? ?? 0F B6 8B 04 01 00 00 45 33 C0 48 8B 4C C8 "
    "40 41 8D 50 28 E8 ?? ?? ?? ?? 85 C0 0F 84 E6 00 00 00 48 8B CF E8 ?? ?? ?? ?? 48 8B F0 48 85 C0 0F 84 D2 00 00 00 48 8B "
    "C8 E8 ?? ?? ?? ?? 83 F8 01 0F 85 C1 00 00 00 33 ED 48 8D 94 24 80 00 00 00 48 8B CF 48 89 AC 24 88 00 00 00 E8 ?? ?? ?? "
    "?? C7 44 24 38 64 00 00 00 48 8D 84 24 88 00 00 00 C7 44 24 30 04 00 00 00 44 8D 4D 03 48 89 44 24 28 4C 8D 84 24 80 00 "
    "00 00 48 8B D6 C7 44 24 20 00 04 00 00 48 8B CB E8 ?? ?? ?? ?? 4C 8B 84 24 88 00 00 00 4D 85 C0 74 5E 8B 84 24 84 00 00 "
    "00 48 8B D7 44 8B 8C 24 80 00 00 00 48 8B CB 89 6C 24 48 89 6C 24 40 C7 44 24 38 3C 00 00 00 48 89 6C 24 30 C7 44 24 28 "
    "27 00 00 00 89 44 24 20 E8 ?? ?? ?? ?? 85 C0 74 1F 8D 55 04 48 8B CB 44 8D 45 0B E8 ?? ?? ?? ?? 8D 45 01 48 8B 5C 24 70 "
    "48 83 C4 50 5F 5E 5D C3 BA 15 00 00 00 4C 8B C7 48 8B CF E8 ?? ?? ?? ?? 48 8B 5C 24 70 33 C0 48 83 C4 50 5F 5E 5D C3";
// Its calls: the game's quest flag (read, set), the player's data (twice), the quest state (twice), the unit's room,
// the room's level, the unit's square, the search for a place, the portal routine, the "I can't" sound.
constexpr size_t kCowGameFlagGet = 0x1B, kCowPlayerData1 = 0x34, kCowQuestState1 = 0x4C, kCowPlayerData2 = 0x65,
                 kCowQuestState2 = 0x7D, kCowUnitRoom = 0x8D, kCowRoomLevel = 0xA1, kCowUnitSquare = 0xC4, kCowFindSpot = 0x100,
                 kCowCreatePortal = 0x148, kCowGameFlagSet = 0x15B, kCowSize = 0x18F;

// The routine of OperateFn 30 (exploding cow, exploding chest), whole: "not in its first mode: 0", the explosion's two
// damage passes, the switch to mode 1, the end-of-animation event from the objects.txt row, 1.
constexpr const char* kOperate30 =
    "40 53 48 83 EC 40 48 8B D9 48 8B 49 08 E8 ?? ?? ?? ?? 85 C0 74 08 33 C0 48 83 C4 40 5B C3 4C 8B 43 10 45 33 C9 48 8B 53 08 "
    "48 8B 0B E8 ?? ?? ?? ?? 4C 8B 43 10 41 B9 01 00 00 00 48 8B 53 08 48 8B 0B E8 ?? ?? ?? ?? 48 8B 4B 08 BA 01 00 00 00 E8 ?? "
    "?? ?? ?? 48 8B 03 8B 53 20 0F B6 88 06 01 00 00 E8 ?? ?? ?? ?? 48 8B 0B 8B 90 9C 00 00 00 33 C0 44 8B 89 70 01 00 00 C1 EA "
    "08 41 FF C1 89 44 24 30 44 03 CA 48 8B 53 08 44 8D 40 01 89 44 24 28 89 44 24 20 E8 ?? ?? ?? ?? 48 8B 4B 08 E8 ?? ?? ?? ?? "
    "85 C0 75 13 48 8D 4C 24 50 88 44 24 50 E8 ?? ?? ?? ?? 84 C0 74 01 CC B8 01 00 00 00 48 83 C4 40 5B C3";
constexpr size_t kOperateMode = 0x0D;   // its call of the routine that gives a unit's mode
constexpr size_t kOperateEntry = 13;    // whole instructions at its entry, no relative ones (shown to the loader)

// The object operate dispatcher: the object's objects.txt row, its OperateFn byte (+0x15E) below 0x4B, the table
// (lea at +0x33), and the argument block it hands the routine: game +0x00, object +0x08, the unit operating it +0x10,
// the object's class +0x20 (the unit's room at +0x55 is asked of the same routine the cube routine uses).
constexpr const char* kDispatch =
    "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 50 48 8B F1 49 8B D8 49 8B C8 48 8B EA E8 ?? ?? ?? ?? 44 0F B6 88 "
    "5E 01 00 00 41 80 F9 4B 73 5F 48 8D 3D ?? ?? ?? ?? 4A 8B 3C CF 48 85 FF 74 4F 48 8B CB 48 89 74 24 20 48 89 5C 24 28 48 89 "
    "6C 24 30 E8 ?? ?? ?? ?? 48 8B D0 48 8B CE E8 ?? ?? ?? ?? 41 B8 03 0B 00 00 48 89 44 24 38 48 8D 15 ?? ?? ?? ?? 48 8B CB E8 "
    "?? ?? ?? ?? 48 8D 4C 24 20 89 44 24 40 FF D7";
constexpr size_t kDispatchTable = 0x33, kDispatchUnitRoom = 0x55;
constexpr int kOperateIndex = 30;

// The transmute's special outputs: the output's type byte (+0x67 of the cubemain row), types 1-4 through a table read
// relative to the image base (the lea at +0x0E, the table at +0x19), called with (game, player, output).
constexpr const char* kCubeDispatch =
    "41 0F B6 4F 67 8D 41 FF 3C 03 77 ?? 8B C1 48 8D 0D ?? ?? ?? ?? 4C 8B 8C C1 ?? ?? ?? ?? 4D 85 C9 74 ?? 4D 8D 47 5A 48 8B D6 "
    "49 8B CC 41 FF D1";
constexpr size_t kCubeDispatchBase = 0x0E, kCubeDispatchTable = 0x19;
constexpr int kCowPortalOutput = 1;  // "Cow Portal" in cubemain's output column

// The portal routine, from its entry to just before its first call into the loader (GetActFromLevelId): the game,
// unit, room, square, level, out pointer, object and the two switches as the cube passes them; "in town only the red
// portal to levels 39 and 133-137".
constexpr const char* kCreatePortal =
    "48 8B C4 48 89 68 20 56 57 41 55 41 56 41 57 48 83 EC 50 45 8B F9 49 8B F8 4C 8B F2 48 8B E9 48 85 C9 75 11 88 48 08 48 8D "
    "48 08 E8 ?? ?? ?? ?? 84 C0 74 01 CC 48 85 FF 75 1A 48 8D 8C 24 80 00 00 00 40 88 BC 24 80 00 00 00 E8 ?? ?? ?? ?? 84 C0 74 "
    "01 CC 48 8B B4 24 B0 00 00 00 48 85 F6 74 07 48 C7 06 00 00 00 00 83 BC 24 C8 00 00 00 00 44 8B AC 24 A8 00 00 00 75 44 4D "
    "85 F6 74 3F 48 8B CF E8 ?? ?? ?? ?? 85 C0 74 33 41 83 FD 27 74 0C 41 8D 85 7B FF FF FF 83 F8 04 77 0A 83 BC 24 B8 00 00 00 "
    "3C 74 17 BA 19 00 00 00 4D 8B C6 49 8B CE E8 ?? ?? ?? ?? 33 C0 E9 D3 01 00 00 0F B6 8D 06 01 00 00 41 8B D5 48 89 9C 24 88 "
    "00 00 00";

// The search for a place, its entry.
constexpr const char* kFindSpot =
    "48 89 5C 24 08 55 56 57 41 54 41 55 41 56 41 57 48 81 EC 90 00 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 84 24 80 00 00 00 "
    "48 8B 8C 24 F8 00 00 00 41 8B C1 41 8B 30 48 8B DA 41 8B 78 04 89 44";

// The game's quest flag, read or set (both are this; they differ in where the last jump goes): the game's quest record
// at +0x21D8, its "ready" field +0x0C, its flags +0x10, then on to the quest-state routine (read) or its setter (set).
constexpr const char* kGameFlag =
    "48 89 5C 24 10 48 89 74 24 18 57 48 83 EC 20 48 8B 99 D8 21 00 00 41 8B F8 8B F2 83 7B 0C 00 75 14 48 8D 4C 24 30 C6 44 24 "
    "30 00 E8 ?? ?? ?? ?? 84 C0 74 01 CC 48 8B 4B 10 44 8B C7 8B D6 48 8B 5C 24 38 48 8B 74 24 40 48 83 C4 20 5F E9";
constexpr size_t kGameFlagJump = 0x4D;

// For the portal's name. The game's Uber Tristram portal routine (cubemain output 3), whole, every call's target left
// open: the player's room, which must be level 0x6D (Harrogath), Hell (difficulty byte 2), the game's "opened" field
// +0x1A5EC clear; the player's square, the search for a place (3, 0x400, 4, 100), CreatePortal with level 0x88 and
// object 0x3C and an out pointer, then - the new portal in hand - "mov dl,88h; call" the setter of its destination
// level; on failure the "I can't" sound.
constexpr const char* kUberPortal =
    "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 60 48 8B D9 48 8B FA 48 8B CA E8 ?? ?? ?? ?? 48 8B F0 48 85 C0 0F 84 0E 01 00 00 "
    "48 8B C8 E8 ?? ?? ?? ?? 83 F8 6D 0F 85 FD 00 00 00 80 BB 04 01 00 00 02 0F 85 F0 00 00 00 83 BB EC A5 01 00 00 0F 85 E3 00 "
    "00 00 48 8D 94 24 80 00 00 00 48 C7 84 24 88 00 00 00 00 00 00 00 48 8B CF E8 ?? ?? ?? ?? C7 44 24 38 64 00 00 00 48 8D 84 "
    "24 88 00 00 00 C7 44 24 30 04 00 00 00 4C 8D 84 24 80 00 00 00 48 89 44 24 28 41 B9 03 00 00 00 48 8B D6 C7 44 24 20 00 04 "
    "00 00 48 8B CB E8 ?? ?? ?? ?? 4C 8B 84 24 88 00 00 00 4D 85 C0 74 7C 44 8B 8C 24 80 00 00 00 48 8D 44 24 50 C7 44 24 48 00 "
    "00 00 00 48 8B D7 C7 44 24 40 00 00 00 00 48 8B CB C7 44 24 38 3C 00 00 00 48 89 44 24 30 8B 84 24 84 00 00 00 C7 44 24 28 "
    "88 00 00 00 89 44 24 20 E8 ?? ?? ?? ?? 85 C0 74 30 48 8B 4C 24 50 48 85 C9 74 07 B2 88 E8 ?? ?? ?? ?? C7 83 EC A5 01 00 01 "
    "00 00 00 B8 01 00 00 00 48 8B 5C 24 70 48 8B 74 24 78 48 83 C4 60 5F C3 BA 15 00 00 00 4C 8B C7 48 8B CF E8 ?? ?? ?? ?? 48 "
    "8B 5C 24 70 33 C0 48 8B 74 24 78 48 83 C4 60 5F C3";
// Its calls: the player's room, the room's level, the player's square, the search, CreatePortal, the setter.
constexpr size_t kUberUnitRoom = 0x18, kUberRoomLevel = 0x2C, kUberUnitSquare = 0x6B, kUberFindSpot = 0xA9,
                 kUberCreatePortal = 0xFE, kUberSetLevel = 0x113;

// The setter of an object's destination level, from its entry to where it takes the object's data: the level a byte,
// the unit not null and of type 2 (an object). (What follows is the store; under D2RLoader a jump into its section.)
constexpr const char* kSetLevel =
    "48 89 5C 24 08 57 48 83 EC 20 0F B6 FA 48 8B D9 48 85 C9 75 13 88 4C 24 38 48 8D 4C 24 38 E8 ?? ?? ?? ?? 84 C0 74 01 CC 83 "
    "3B 02 74 14 48 8D 4C 24 38 C6 44 24 38 00 E8 ?? ?? ?? ?? 84 C0 74 01 CC 48 8B 43 10";

// The portal partner lookup (the portal's operate routine asks it where its partner is), from its entry to where it
// reads the partner's square: the portal's destination level (the reader's call at +0x39, 16 bits used), that level's
// act (GetActFromLevelId at +0x48, the call that follows the CreatePortal pattern above, at +0xD0 there), the game's
// acts at +0x190.
constexpr const char* kPartnerLookup =
    "48 89 5C 24 10 48 89 6C 24 18 48 89 74 24 20 57 41 56 41 57 48 83 EC 30 48 8B FA 48 8B D9 48 85 D2 75 13 48 8D 4C 24 50 88 "
    "54 24 50 E8 ?? ?? ?? ?? 84 C0 74 01 CC 48 8B CF E8 ?? ?? ?? ?? 0F B6 8B 06 01 00 00 0F B7 D0 E8 ?? ?? ?? ?? 0F B6 C8 48 8D "
    "B3 90 01 00 00 8B E9 48 8B 47 10 48 89 4C 24 50 44 8B 70 24 44 8B 78 28";
constexpr size_t kLookupGetLevel = 0x39, kLookupAct = 0x48, kCreatePortalAct = 0xD0;

// The reader of an object's destination level, from its entry to where it takes the object's data.
constexpr const char* kGetLevel =
    "40 53 48 83 EC 20 48 8B D9 48 85 C9 75 13 88 4C 24 30 48 8D 4C 24 30 E8 ?? ?? ?? ?? 84 C0 74 01 CC 83 3B 02 74 14 48 8D 4C "
    "24 30 C6 44 24 30 00 E8 ?? ?? ?? ?? 84 C0 74 01 CC 48 8B 43 10";

// --- the game's data, as the routines above use it --------------------------------------------------------------------
constexpr size_t kUnitType = 0x00, kUnitClass = 0x04, kUnitId = 0x08, kUnitData = 0x10, kUnitPath = 0x38;
constexpr uint32_t kPlayer = 0, kObject = 2;
constexpr size_t kGameDifficulty = 0x104, kGameTables = 0x106, kGameQuests = 0x21D8;
constexpr size_t kQuestsReady = 0x0C, kQuestsFlags = 0x10;
constexpr size_t kPlayerQuests = 0x40;
constexpr size_t kOpGame = 0x00, kOpObject = 0x08, kOpUnit = 0x10, kOpClass = 0x20, kOpSize = 0x28;
constexpr int32_t kExplodingCow = 250, kTristram = 38, kMooMooFarm = 39, kRedPortal = 60;
constexpr int32_t kOpenedQuest = 4, kOpenedFlag = 11;            // the game's "a cow portal was opened" flag
constexpr int32_t kClassicQuest = 26, kExpansionQuest = 40, kQuestDone = 0;
constexpr uint8_t kClassicTables = 1;
constexpr int32_t kSpotSize = 3, kSpotMask = 0x400, kSpotStep = 4, kSpotRadius = 100;

struct Square {
  int32_t x = 0, y = 0;
};

using OperateFn = int32_t(__fastcall*)(void* op, void* second);
using ModeFn = int32_t(__fastcall*)(void* unit);
using GameFlagGetFn = int32_t(__fastcall*)(void* game, int32_t quest, int32_t flag);
using GameFlagSetFn = void(__fastcall*)(void* game, int32_t quest, int32_t flag);
using QuestStateFn = int32_t(__fastcall*)(void* record, int32_t quest, int32_t flag);
using PlayerDataFn = void*(__fastcall*)(void* unit);
using UnitRoomFn = void*(__fastcall*)(void* unit);
using RoomLevelFn = int32_t(__fastcall*)(void* room);
using UnitSquareFn = void(__fastcall*)(void* unit, Square* out);
using FindSpotFn = void(__fastcall*)(void* game, void* room, Square* square, int32_t size, int32_t mask, void** out_room, int32_t step,
                                     int32_t radius);
using CreatePortalFn = int32_t(__fastcall*)(void* game, void* unit, void* room, int32_t x, int32_t y, int32_t level, void** out_portal,
                                            int32_t object, int32_t exact, int32_t anywhere);
using SetLevelFn = void(__fastcall*)(void* object, int32_t level);  // the level is taken as a byte
using GetLevelFn = uint32_t(__fastcall*)(void* object);           // 16 bits under D2RLoader
constexpr size_t kObjectData = 0x80;                                // what is read of an object's data before the setter is asked
constexpr uint32_t kLevelMask = 0xFFFF;

struct Game {
  const uint8_t* operate = nullptr;  // hooked
  const uint8_t* cow_portal = nullptr;
  const uint8_t* dispatch = nullptr;
  const uint8_t* operate_table = nullptr;
  const uint8_t* cube_table = nullptr;
  const uint8_t* cube_stub = nullptr;
  ModeFn mode = nullptr;
  GameFlagGetFn flag_get = nullptr;
  GameFlagSetFn flag_set = nullptr;
  QuestStateFn quest_state = nullptr;
  PlayerDataFn player_data = nullptr;
  UnitRoomFn unit_room = nullptr;
  RoomLevelFn room_level = nullptr;
  UnitSquareFn unit_square = nullptr;
  FindSpotFn find_spot = nullptr;
  CreatePortalFn create_portal = nullptr;
  // The portal's name: all four, or none (then the portal keeps the game's name, as in 0.1.0).
  const uint8_t* uber_portal = nullptr;
  const uint8_t* partner_lookup = nullptr;
  SetLevelFn set_level = nullptr;
  GetLevelFn get_level = nullptr;
  uintptr_t base = 0;
};
Game g_game;
const char* g_naming_missing = nullptr;  // why the portal's name cannot be given (nullptr: it can)
std::atomic<int> g_bound{0};  // 0 not yet, 1 found and hooked, -1 not as expected (nothing hooked), -2 off, 2 unloaded
OperateFn g_original = nullptr;  // the game's routine behind the hook

// What the portal's name needs, once the rest is found (see the top): sets them in g_game, or says in
// g_naming_missing what was not as expected and leaves them all unset.
void locate_naming(const Range& text, const uint8_t* unit_room, const uint8_t* room_level, const uint8_t* unit_square,
                   const uint8_t* find_spot, const uint8_t* create_portal) {
  const auto in_code = [&](const uint8_t* p) { return text.has(p, 0x20); };
  const auto is = [&](const uint8_t* at, const char* pattern) {
    const Pattern p = parse(pattern);
    return in_code(at) && text.has(at, p.size) && matches(at, p);
  };
  g_naming_missing = nullptr;
  const auto refuse = [](const char* what) { g_naming_missing = what; };
  const uint8_t* uber[2] = {};
  if (find(text.from, text.size, kUberPortal, uber) != 1) return refuse("the game's Uber Tristram portal routine");
  if (target_of(uber[0] + kUberUnitRoom) != unit_room || target_of(uber[0] + kUberRoomLevel) != room_level ||
      target_of(uber[0] + kUberUnitSquare) != unit_square || target_of(uber[0] + kUberFindSpot) != find_spot ||
      target_of(uber[0] + kUberCreatePortal) != create_portal)
    return refuse("the game's Uber Tristram portal routine (its calls are not the routines the cube's cow portal routine uses)");
  const uint8_t* set_level = target_of(uber[0] + kUberSetLevel);
  if (!is(set_level, kSetLevel)) return refuse("the setter of a portal's destination level (the one the Uber Tristram portal routine calls)");
  const uint8_t* lookup[2] = {};
  if (find(text.from, text.size, kPartnerLookup, lookup) != 1) return refuse("the game's portal partner lookup");
  if (!text.has(create_portal + kCreatePortalAct, 5) || create_portal[kCreatePortalAct] != 0xE8 ||
      target_of(lookup[0] + kLookupAct) != target_of(create_portal + kCreatePortalAct))
    return refuse("the game's portal partner lookup (its level-to-act call is not the portal routine's)");
  const uint8_t* get_level = target_of(lookup[0] + kLookupGetLevel);
  if (!is(get_level, kGetLevel) || get_level == set_level)
    return refuse("the reader of a portal's destination level (the one the partner lookup calls)");
  g_game.uber_portal = uber[0];
  g_game.partner_lookup = lookup[0];
  g_game.set_level = reinterpret_cast<SetLevelFn>(const_cast<uint8_t*>(set_level));
  g_game.get_level = reinterpret_cast<GetLevelFn>(const_cast<uint8_t*>(get_level));
}

// Finds everything, or says in `missing` what was not as expected. Nothing of the game is touched. What the portal's
// name needs is optional: g_naming_missing says whether it was found.
bool locate(uintptr_t base, const char** missing) {
  Range image, text;
  *missing = nullptr;
  g_game = Game{};
  g_naming_missing = "the routines the cow portal itself needs";
  if (!code_of(base, &image, &text)) {
    *missing = "the game's code (it cannot be read)";
    return false;
  }
  const auto one = [&](const char* pattern, const char* what) -> const uint8_t* {
    const uint8_t* at[2] = {};
    if (find(text.from, text.size, pattern, at) == 1) return at[0];
    if (!*missing) *missing = what;
    return nullptr;
  };
  const uint8_t* cow = one(kCowPortal, "the cube's cow portal routine");
  const uint8_t* operate = one(kOperate30, "the routine of OperateFn 30 (exploding cow and chest)");
  const uint8_t* dispatch = one(kDispatch, "the object operate dispatcher");
  const uint8_t* cube = one(kCubeDispatch, "the transmute's call of its special outputs");
  if (*missing) return false;
  const auto in_code = [&](const uint8_t* p) { return text.has(p, 0x20); };
  const auto is = [&](const uint8_t* at, const char* pattern) { return in_code(at) && text.has(at, parse(pattern).size) && matches(at, parse(pattern)); };
  // The cube's routine and what it calls.
  const uint8_t* flag_get = target_of(cow + kCowGameFlagGet);
  const uint8_t* flag_set = target_of(cow + kCowGameFlagSet);
  const uint8_t* player_data = target_of(cow + kCowPlayerData1);
  const uint8_t* quest_state = target_of(cow + kCowQuestState1);
  const uint8_t* unit_room = target_of(cow + kCowUnitRoom);
  const uint8_t* room_level = target_of(cow + kCowRoomLevel);
  const uint8_t* unit_square = target_of(cow + kCowUnitSquare);
  const uint8_t* find_spot = target_of(cow + kCowFindSpot);
  const uint8_t* create_portal = target_of(cow + kCowCreatePortal);
  const uint8_t* mode = target_of(operate + kOperateMode);
  if (target_of(cow + kCowPlayerData2) != player_data || target_of(cow + kCowQuestState2) != quest_state)
    *missing = "the cube's cow portal routine (its two quest checks call different routines)";
  else if (!in_code(flag_get) || !in_code(flag_set) || !in_code(player_data) || !in_code(quest_state) || !in_code(unit_room) ||
           !in_code(room_level) || !in_code(unit_square) || !in_code(mode))
    *missing = "a routine the cube's cow portal routine calls (it is outside the game's code)";
  else if (!is(flag_get, kGameFlag) || !is(flag_set, kGameFlag))
    *missing = "the game's quest flag routines the cube's cow portal routine calls";
  else if (target_of(flag_get + kGameFlagJump) != quest_state || target_of(flag_set + kGameFlagJump) == quest_state)
    *missing = "the game's quest flag routines (read and set are not where the cube's routine has them)";
  else if (!is(find_spot, kFindSpot))
    *missing = "the search for a place the cube's cow portal routine calls";
  else if (!is(create_portal, kCreatePortal))
    *missing = "the portal routine the cube's cow portal routine calls";
  else if (target_of(dispatch + kDispatchUnitRoom) != unit_room)
    *missing = "the unit's room routine (the operate dispatcher and the cube's routine use different ones)";
  if (*missing) return false;
  // The operate table's entry 30 must be the routine found.
  const uint8_t* table = lea_of(dispatch + kDispatchTable);
  if (!image.has(table, 8 * (kOperateIndex + 1)) || !readable(table, 8 * (kOperateIndex + 1)) ||
      read<uintptr_t>(table, 8 * kOperateIndex) != reinterpret_cast<uintptr_t>(operate)) {
    *missing = "the operate table (its entry 30 is not the exploding objects' routine)";
    return false;
  }
  // The cube's special outputs: the table read relative to the image base, its "Cow Portal" entry a jump to the
  // routine found.
  const uint8_t* cube_base = lea_of(cube + kCubeDispatchBase);
  const uint8_t* cube_table = cube_base + i32_at(cube + kCubeDispatchTable);
  if (cube_base != reinterpret_cast<const uint8_t*>(base) || !image.has(cube_table, 8 * (kCowPortalOutput + 1)) ||
      !readable(cube_table, 8 * (kCowPortalOutput + 1))) {
    *missing = "the transmute's table of special outputs";
    return false;
  }
  const auto* stub = reinterpret_cast<const uint8_t*>(read<uintptr_t>(cube_table, 8 * kCowPortalOutput));
  if (!in_code(stub) || stub[0] != 0xE9 || target_of(stub) != cow) {
    *missing = "the transmute's \"Cow Portal\" output (it does not lead to the cow portal routine found)";
    return false;
  }
  g_game.operate = operate;
  g_game.cow_portal = cow;
  g_game.dispatch = dispatch;
  g_game.operate_table = table;
  g_game.cube_table = cube_table;
  g_game.cube_stub = stub;
  g_game.mode = reinterpret_cast<ModeFn>(const_cast<uint8_t*>(mode));
  g_game.flag_get = reinterpret_cast<GameFlagGetFn>(const_cast<uint8_t*>(flag_get));
  g_game.flag_set = reinterpret_cast<GameFlagSetFn>(const_cast<uint8_t*>(flag_set));
  g_game.quest_state = reinterpret_cast<QuestStateFn>(const_cast<uint8_t*>(quest_state));
  g_game.player_data = reinterpret_cast<PlayerDataFn>(const_cast<uint8_t*>(player_data));
  g_game.unit_room = reinterpret_cast<UnitRoomFn>(const_cast<uint8_t*>(unit_room));
  g_game.room_level = reinterpret_cast<RoomLevelFn>(const_cast<uint8_t*>(room_level));
  g_game.unit_square = reinterpret_cast<UnitSquareFn>(const_cast<uint8_t*>(unit_square));
  g_game.find_spot = reinterpret_cast<FindSpotFn>(const_cast<uint8_t*>(find_spot));
  g_game.create_portal = reinterpret_cast<CreatePortalFn>(const_cast<uint8_t*>(create_portal));
  g_game.base = base;
  locate_naming(text, unit_room, room_level, unit_square, find_spot, create_portal);
  return true;
}

// --- the server's thread: an exploding object operated ----------------------------------------------------------------
// A unit as far as the plugin reads it, when it can be read.
bool unit_ok(const void* unit) { return unit && readable(unit, kUnitPath + 8); }

// An object's room, as the cube routine asks for a unit's room - only when its position can be read.
void* object_room(void* object) {
  const void* path = read<const void*>(object, kUnitPath);
  if (!path || !readable(path, 0x18)) return nullptr;
  void* room = g_game.unit_room(object);
  return room && readable(room, 0x20) ? room : nullptr;
}

bool object_square(void* object, Square* out) {
  const void* path = read<const void*>(object, kUnitPath);
  if (!path || !readable(path, 0x18)) return false;
  g_game.unit_square(object, out);
  return true;
}

const char* class_name(uint32_t c) {
  static const char* const names[] = {"Amazon", "Sorceress", "Necromancer", "Paladin", "Barbarian", "Druid", "Assassin"};
  return c < sizeof(names) / sizeof(names[0]) ? names[c] : "a character";
}

const char* difficulty_name(uint8_t d) { return d == 0 ? "Normal" : d == 1 ? "Nightmare" : d == 2 ? "Hell" : "?"; }

// "'Name' (Barbarian, unit id 1)" - the name only when the player's data begins with a plain, ended name.
void describe_player(void* unit, void* data, char* out, size_t size) {
  char name[20] = "";
  if (data && readable(data, 16)) {
    const auto* text = static_cast<const uint8_t*>(data);
    size_t n = 0;
    while (n < 16 && text[n] >= 0x20 && text[n] != 0x7F) ++n;
    if (n >= 2 && n < 16 && text[n] == 0) {
      name[0] = '\'';
      std::memcpy(name + 1, text, n);
      name[n + 1] = '\'';
      name[n + 2] = ' ';
      name[n + 3] = 0;
    }
  }
  const uint32_t c = read<uint32_t>(unit, kUnitClass);
  std::snprintf(out, size, "%s(%s, class %u, unit id %u)", name, class_name(c), c, read<uint32_t>(unit, kUnitId));
}

struct Eligibility {
  bool ok = false;
  const char* why = "";
  int32_t quest = 0;
  uint8_t difficulty = 0, tables = 0;
};

// The cube routine's checks 1 and 2, with its own routines.
Eligibility eligible(void* game, void* player) {
  Eligibility e;
  if (!readable(game, kGameQuests + 8)) {
    e.why = "the game could not be read";
    return e;
  }
  e.difficulty = read<uint8_t>(game, kGameDifficulty);
  e.tables = read<uint8_t>(game, kGameTables);
  e.quest = e.tables == kClassicTables ? kClassicQuest : kExpansionQuest;
  const void* quests = read<const void*>(game, kGameQuests);
  if (!quests || !readable(quests, kQuestsFlags + 8) || read<int32_t>(quests, kQuestsReady) == 0 ||
      !read<const void*>(quests, kQuestsFlags)) {
    e.why = "the game's quest record could not be read";
    return e;
  }
  if (g_game.flag_get(game, kOpenedQuest, kOpenedFlag)) {
    e.why = "a cow portal was already opened in this game (the game's flag, quest 4 flag 11, is set: by the cube or by this plugin)";
    return e;
  }
  if (e.difficulty > 2) {
    e.why = "the game's difficulty could not be read";
    return e;
  }
  void* data = g_game.player_data(player);
  if (!data || !readable(data, kPlayerQuests + 3 * 8)) {
    e.why = "the player's data could not be read";
    return e;
  }
  void* record = read<void*>(data, kPlayerQuests + 8 * e.difficulty);
  if (!record || !readable(record, 8) || !read<const void*>(record, 0)) {
    e.why = "the player's quest record for this difficulty could not be read";
    return e;
  }
  if (!g_game.quest_state(record, e.quest, kQuestDone)) {
    e.why = e.tables == kClassicTables ? "the player has not completed Terror's End (Diablo, quest 26) on this difficulty (classic game)"
                                       : "the player has not completed Eve of Destruction (Baal, quest 40) on this difficulty";
    return e;
  }
  e.ok = true;
  return e;
}

// The portal's name: what came of giving the new portal level 39.
struct Naming {
  enum State { kNamed, kNotFound, kUnreadable, kNotTaken } state = kNotFound;
  uint32_t before = 0, after = 0;
};

const char* level_name(uint32_t level) {
  switch (level) {
    case 1: return "Rogue Encampment";
    case 4: return "Stony Field";
    case 38: return "Tristram";
    case 39: return "Moo Moo Farm";
    default: return "another level";
  }
}

// Right after the portal routine, as the game's Uber Tristram portal routine does: the new portal's destination level
// (the field its hover name comes from) set to 39 with the game's own setter, read before and after with its reader.
Naming name_portal(void* portal) {
  Naming r;
  if (!g_game.set_level || !g_game.get_level) return r;
  if (!unit_ok(portal) || read<uint32_t>(portal, kUnitType) != kObject || read<int32_t>(portal, kUnitClass) != kRedPortal ||
      !readable(read<const void*>(portal, kUnitData), kObjectData)) {
    r.state = Naming::kUnreadable;
    return r;
  }
  r.before = g_game.get_level(portal) & kLevelMask;
  g_game.set_level(portal, kMooMooFarm);
  r.after = g_game.get_level(portal) & kLevelMask;
  r.state = r.after == static_cast<uint32_t>(kMooMooFarm) ? Naming::kNamed : Naming::kNotTaken;
  return r;
}

void log_naming(unsigned n, uint32_t portal_id, const Naming& r) {
  const unsigned long long setter = g_game.set_level ? reinterpret_cast<uintptr_t>(g_game.set_level) - g_game.base : 0;
  switch (r.state) {
    case Naming::kNamed:
      logf(false, "Cow click #%u: portal object id %u named for the Cow Level: its destination level, which its hover name is read from, "
           "was %u (%s%s) and is now 39 (Moo Moo Farm), so the name shown is the game's own text for the Cow Level, in each player's "
           "language - set with the game's routine +0x%llX, as the game names its Uber Tristram portal.", n, portal_id, r.before,
           level_name(r.before), r.before == 4 ? ", the name the game gives a red portal standing in Tristram" : "", setter);
      break;
    case Naming::kNotFound:
      logf(false, "Cow click #%u: portal object id %u keeps the name the game gives a red portal in Tristram (Stony Field): what is needed "
           "to name it was not found at start (%s).", n, portal_id, g_naming_missing ? g_naming_missing : "-");
      break;
    case Naming::kUnreadable:
      logf(true, "Cow click #%u: the new portal could not be read as a red portal object, so it was not named; it keeps the name the game "
           "gives it (Stony Field).", n);
      break;
    case Naming::kNotTaken:
      logf(true, "Cow click #%u: portal object id %u: the game's routine +0x%llX was asked to give it level 39, but it reads level %u (%s) "
           "afterwards (before: %u); its hover name is that level's.", n, portal_id, setter, r.after, level_name(r.after), r.before);
      break;
  }
}

std::atomic<unsigned> g_clicks{0}, g_portals{0}, g_lines{0};
std::atomic<int> g_busy{0};
constexpr unsigned kMaxLines = 400;  // log lines about clicks in one session

bool may_log() { return ++g_lines <= kMaxLines; }

// What was read before the game's routine ran.
struct Click {
  void* game = nullptr;
  void* object = nullptr;
  void* unit = nullptr;
  int32_t mode_before = -1;
};

// Whether this operate is one of object 250 (read before the game's routine runs). Anything else: false, no log.
bool is_cow(void* op, Click* c) {
  if (!op || !readable(op, kOpSize)) return false;
  if (read<int32_t>(op, kOpClass) != kExplodingCow) return false;
  c->game = read<void*>(op, kOpGame);
  c->object = read<void*>(op, kOpObject);
  c->unit = read<void*>(op, kOpUnit);
  if (!c->game || !unit_ok(c->object) || read<uint32_t>(c->object, kUnitType) != kObject ||
      read<int32_t>(c->object, kUnitClass) != kExplodingCow)
    return false;
  c->mode_before = g_game.mode(c->object);
  return true;
}

// After the game's routine: the cube's steps where the cow exploded just now in Tristram.
void after_cow(const Click& c, int32_t result) {
  const unsigned n = ++g_clicks;
  void* room = object_room(c.object);
  const int32_t level = room ? g_game.room_level(room) : -1;
  Square cow;
  const bool have_cow = object_square(c.object, &cow);
  const uint32_t cow_id = read<uint32_t>(c.object, kUnitId);
  if (!result) {
    if (may_log())
      logf(false, "Cow click #%u: the exploding cow (object id %u, level %d, square %d,%d) did not explode now (it is in mode %d, the game "
           "explodes it once): nothing to do.", n, cow_id, level, cow.x, cow.y, c.mode_before);
    return;
  }
  if (level != kTristram || !room || !have_cow) {
    if (may_log())
      logf(false, "Cow click #%u: an exploding cow exploded in level %d (not Tristram, level 38)%s: the plugin does nothing there.", n, level,
           room && have_cow ? "" : " - or its room or square could not be read");
    return;
  }
  if (!unit_ok(c.unit) || read<uint32_t>(c.unit, kUnitType) != kPlayer) {
    if (may_log())
      logf(false, "Cow click #%u: the cow (object id %u) exploded in Tristram, set off by a unit that is not a player (type %d): no portal.", n,
           cow_id, unit_ok(c.unit) ? static_cast<int>(read<uint32_t>(c.unit, kUnitType)) : -1);
    return;
  }
  char who[120];
  describe_player(c.unit, read<void*>(c.unit, kUnitData), who, sizeof(who));
  const Eligibility e = eligible(c.game, c.unit);
  const char* game_type = e.tables == kClassicTables ? "classic" : "expansion";
  if (!e.ok) {
    if (may_log())
      logf(false, "Cow click #%u: the cow (object id %u) exploded in Tristram at %d,%d, set off by player %s; %s, %s game (table set %u). Not "
           "eligible: %s. Only the explosion, as the game has it.", n, cow_id, cow.x, cow.y, who, difficulty_name(e.difficulty), game_type,
           e.tables, e.why);
    return;
  }
  // The cube's search for a place (from the cow's square, in the cow's room), then its portal routine.
  Square spot = cow;
  void* spot_room = nullptr;
  g_game.find_spot(c.game, room, &spot, kSpotSize, kSpotMask, &spot_room, kSpotStep, kSpotRadius);
  if (!spot_room) {
    if (may_log())
      logf(true, "Cow click #%u: the cow (object id %u) exploded in Tristram at %d,%d, set off by player %s, who is eligible (%s, quest %d done), "
           "but the game's search found no place for a portal within %d squares of the cow: no portal; the game's flag stays clear.", n, cow_id,
           cow.x, cow.y, who, difficulty_name(e.difficulty), e.quest, kSpotRadius);
    return;
  }
  void* portal = nullptr;
  if (!g_game.create_portal(c.game, c.unit, spot_room, spot.x, spot.y, kMooMooFarm, &portal, kRedPortal, 0, 0)) {
    if (may_log())
      logf(true, "Cow click #%u: the cow (object id %u) exploded in Tristram at %d,%d, set off by player %s, who is eligible; the game's portal "
           "routine did not open a portal at %d,%d (it returned 0): no portal; the game's flag stays clear.", n, cow_id, cow.x, cow.y, who,
           spot.x, spot.y);
    return;
  }
  const Naming named = name_portal(portal);
  g_game.flag_set(c.game, kOpenedQuest, kOpenedFlag);
  ++g_portals;
  Square at = spot;
  uint32_t portal_id = 0, portal_class = 0;
  bool portal_read = false;
  if (unit_ok(portal) && read<uint32_t>(portal, kUnitType) == kObject) {
    portal_read = object_square(portal, &at);
    portal_id = read<uint32_t>(portal, kUnitId);
    portal_class = read<uint32_t>(portal, kUnitClass);
  }
  const int dx = at.x - cow.x, dy = at.y - cow.y;
  const int apart = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy);
  if (may_log()) {
    char portal_text[120];
    if (portal_read)
      std::snprintf(portal_text, sizeof(portal_text), "object id %u (class %u) at %d,%d", portal_id, portal_class, at.x, at.y);
    else
      std::snprintf(portal_text, sizeof(portal_text), "(its unit could not be read; the place asked for was %d,%d)", spot.x, spot.y);
    logf(false, "Cow click #%u: the cow (object id %u) exploded in Tristram at %d,%d, set off by player %s; %s, %s game (table set %u); "
         "eligible (quest %d done, no cow portal yet in this game). PORTAL OPENED: red portal %s in Tristram, %d squares from the cow (place "
         "searched from the cow: %d,%d), to the Moo Moo Farm (level 39), linked by the game to a portal at the farm's arrival spot. The game's "
         "flag \"a cow portal was opened in this game\" (quest 4 flag 11) is now set, as the cube sets it. (Portals opened this session: %u.)",
         n, cow_id, cow.x, cow.y, who, difficulty_name(e.difficulty), game_type, e.tables, e.quest, portal_text, apart, spot.x, spot.y,
         g_portals.load());
  }
  if (may_log()) log_naming(n, portal_id, named);
}

int32_t operate(void* op, void* second) {
  Click c;
  const bool watch = g_bound.load() == 1 && g_enabled.load() && is_cow(op, &c);
  const int32_t result = g_original(op, second);
  if (watch && g_busy.exchange(1) == 0) {
    after_cow(c, result);
    g_busy = 0;
  }
  return result;
}

int32_t __fastcall on_operate(void* op, void* second) noexcept { return operate(op, second); }

// Runs once, beside the game's start-up: the routines found, then the hook put in. Says what came of it.
[[maybe_unused]] DWORD WINAPI bind(void*) {
  const D2RL::PluginContext* context = g_ctx;
  const uintptr_t base = context ? context->exeBase : 0;
  const char* missing = nullptr;
  if (!locate(base, &missing)) {
    logf(true, "Not found the way expected in this game build: %s. Nothing of the game was touched: the cow explodes as the game has it and no "
         "portal opens there; the cube is as always.", missing);
    g_bound = -1;
    return 0;
  }
  const auto rva = [&](const void* p) { return static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(p) - base); };
  // The loader puts the hook in, shown the routine's first whole instructions as they are now (it refuses bytes that
  // changed, and a routine another plugin has hooked already).
  uint8_t entry[kOperateEntry];
  std::memcpy(entry, g_game.operate, sizeof(entry));
  if (!context->InstallInlineHook(rva(g_game.operate), entry, static_cast<uint32_t>(sizeof(entry)), static_cast<OperateFn>(&on_operate),
                                  &g_original) ||
      !g_original) {
    logf(true, "The loader did not put the hook on the exploding objects' routine (+0x%llX) - another plugin may have it. Nothing of the game "
         "was changed: the cow explodes as the game has it and no portal opens there.", rva(g_game.operate));
    g_bound = -1;
    return 0;
  }
  char naming[320];
  if (g_naming_missing) {
    logf(true, "The portal's name cannot be given in this game build: %s is not as expected. The cow portal opens as before and keeps the "
         "name the game gives a red portal in Tristram (Stony Field).", g_naming_missing);
    std::snprintf(naming, sizeof(naming), "Portal name: left as the game gives it (see the line before).");
  } else {
    std::snprintf(naming, sizeof(naming),
                  "Portal name: the Uber Tristram portal routine +0x%llX gives the setter of a portal's destination level +0x%llX, the "
                  "partner lookup +0x%llX its reader +0x%llX; the Tristram portal is given level 39, the Cow Level's name.",
                  rva(g_game.uber_portal), rva(reinterpret_cast<const void*>(g_game.set_level)), rva(g_game.partner_lookup),
                  rva(reinterpret_cast<const void*>(g_game.get_level)));
  }
  g_bound = 1;
  logf(false,
       "Ready: the routine of OperateFn 30 (exploding cow and chest) +0x%llX is hooked (operate table +0x%llX entry %d, dispatcher +0x%llX). "
       "The cube's cow portal routine +0x%llX (transmute output table +0x%llX entry %d -> +0x%llX) gives what is used, as the cube uses it: "
       "game flag read +0x%llX / set +0x%llX (quest 4 flag 11), quest state +0x%llX (quest 26 in a classic game, else 40, flag 0), player data "
       "+0x%llX, unit's room +0x%llX, room's level +0x%llX, unit's square +0x%llX, search for a place +0x%llX (size 3, mask 0x400, 4, 100), "
       "portal +0x%llX (level 39, object 60, 0, 0); a unit's mode +0x%llX. %s Watching: object 250 in level 38, set off by a player.",
       rva(g_game.operate), rva(g_game.operate_table), kOperateIndex, rva(g_game.dispatch), rva(g_game.cow_portal), rva(g_game.cube_table),
       kCowPortalOutput, rva(g_game.cube_stub), rva(reinterpret_cast<const void*>(g_game.flag_get)), rva(reinterpret_cast<const void*>(g_game.flag_set)),
       rva(reinterpret_cast<const void*>(g_game.quest_state)), rva(reinterpret_cast<const void*>(g_game.player_data)),
       rva(reinterpret_cast<const void*>(g_game.unit_room)), rva(reinterpret_cast<const void*>(g_game.room_level)),
       rva(reinterpret_cast<const void*>(g_game.unit_square)), rva(reinterpret_cast<const void*>(g_game.find_spot)),
       rva(reinterpret_cast<const void*>(g_game.create_portal)), rva(reinterpret_cast<const void*>(g_game.mode)), naming);
  return 0;
}

[[maybe_unused]] HANDLE g_binder = nullptr;

}  // namespace

#ifndef CONVENIENT_COWS_TEST
D2RL_PLUGIN_EXPORT auto D2RLoaderGetPluginInfo() noexcept -> const D2RL::PluginInfo* { return &kInfo; }

D2RL_PLUGIN_EXPORT auto D2RLoaderLoadPlugin(const D2RL::PluginContext* context) noexcept -> bool {
  if (!context) return false;
  g_ctx = context;
  load_config();
  if (!g_enabled.load()) {
    g_bound = -2;
    logf(false, "Switched off in the settings (enabled = false): nothing of the game is hooked; the cow and the cube are the game's own.");
    return true;
  }
  g_binder = CreateThread(nullptr, 0, bind, nullptr, 0, nullptr);
  if (!g_binder) bind(nullptr);
  return true;
}

D2RL_PLUGIN_EXPORT void D2RLoaderUnloadPlugin() noexcept {
  if (g_binder) {
    WaitForSingleObject(g_binder, 5000);
    CloseHandle(g_binder);
    g_binder = nullptr;
  }
  // The hook stays the loader's; from here on it hands every call to the game's own routine.
  if (g_bound.load() == 1) g_bound = 2;
  g_ctx = nullptr;
}
#endif
