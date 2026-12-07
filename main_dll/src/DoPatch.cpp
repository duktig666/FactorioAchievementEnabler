#include "Common.h"
#include "DoPatch.h"
//#include "PatchUtil.h"
#include "SnR_Engine.h"
#include "DetourXS/detourxs.h"
#include <cstdarg>
#include <cstring>
#include <string>
#include <vector>

#define __ENABLE_CONSOLE 1

uAddr uBase;

using SnR_Engine::SearchMode_Search;
using SnR_Engine::SearchMode_Skip;
using SnR_Engine::SearchMode_Replace;
using SnR_Engine::SearchMode_EOF;

struct PatchDef {
  const char *name;
  std::vector<ubyte> search;
  std::vector<ubyte> patch;
};

/*
 * Patch list.
 *
 * The first block are the patterns shipped with v1.0.17 (Factorio 2.1.7 and
 * older). They are kept untouched so older builds keep working.
 *
 * The second block adds patterns for Factorio 2.1.25 (build 88022). The layout
 * of the achievement code changed enough that the legacy signatures match
 * nothing at all, so new ones are required.
 *
 * Notes on the 2.1.25 layout:
 *  - The "is this mod affecting achievements" test is inlined at several
 *    call sites, so each site needs its own signature.
 *  - `0x3067C0` is the shared isVanilla() helper. It is called from the
 *    achievement manager constructor for both the save-file choice
 *    (achievements.dat vs achievements-modded.dat) and the modded flag,
 *    and those two call sites are still covered by the legacy patterns 5 and 6.
 */
static std::vector<PatchDef> buildPatches() {
  std::vector<PatchDef> p;

  // ---------------------------------------------------------------- legacy
  // 1: AchievementStats::allowed
  p.push_back({"legacy 1: AchievementStats::allowed",
               {SearchMode_Search, 1, 0x75, SearchMode_Skip, 1, SearchMode_Search, 2,
                0x80, 0xbf, SearchMode_Skip, 5, SearchMode_Search, 1, 0x75,
                SearchMode_Skip, 1, SearchMode_Search, 3, 0x48, 0x8b, 0x9f,
                SearchMode_Skip, 4, SearchMode_Search, 4, 0x48, 0x85, 0xdb, 0x74,
                SearchMode_EOF},
               {SearchMode_Skip, 21, SearchMode_Replace, 1, 0xEB, SearchMode_EOF}});

  // 2: SteamContext::setStat, SteamContext::unlockAchievement
  p.push_back({"legacy 2: SteamContext::setStat/unlockAchievement",
               {SearchMode_Search, 5, 0x48, 0x8b, 0x08, 0x80, 0x79, SearchMode_Skip, 2,
                SearchMode_Search, 1, 0x74, SearchMode_Skip, 1, SearchMode_Search, 2,
                0x80, 0x79, SearchMode_Skip, 2, SearchMode_Search, 1, 0x74,
                SearchMode_Skip, 1, SearchMode_Search, 2, 0x80, 0x79,
                SearchMode_Skip, 2, SearchMode_Search, 1, 0x74, SearchMode_EOF},
               {SearchMode_Skip, 7, SearchMode_Replace, 1, 0xEB, SearchMode_EOF}});

  // 3: AchievementGUI::updateModdedLabel, SteamContext::unlockAchievementsThatAreOnSteamButArentActivatedLocally
  p.push_back({"legacy 3: AchievementGUI::updateModdedLabel",
               {SearchMode_Search, 5, 0x48, 0x8b, 0x02, 0x80, 0x78, SearchMode_Skip, 2,
                SearchMode_Search, 1, 0x74, SearchMode_Skip, 1, SearchMode_Search, 2,
                0x80, 0x78, SearchMode_Skip, 2, SearchMode_Search, 1, 0x74,
                SearchMode_Skip, 1, SearchMode_Search, 2, 0x80, 0x78, SearchMode_EOF},
               {SearchMode_Skip, 7, SearchMode_Replace, 1, 0xEB, SearchMode_EOF}});

  // 4: SteamContext::onUserStatsReceived
  p.push_back({"legacy 4: SteamContext::onUserStatsReceived",
               {SearchMode_Search, 1, 0x8B, SearchMode_Skip, 1, SearchMode_Search, 1, 0x08,
                SearchMode_Skip, 1, SearchMode_Search, 1, 0x3B, SearchMode_Skip, 1,
                SearchMode_Search, 7, 0x74, 0x22, 0x48, 0x8B, 0x01, 0x80, 0x78,
                SearchMode_EOF},
               {SearchMode_Skip, 6, SearchMode_Replace, 1, 0x75, SearchMode_EOF}});

  // 5: PlayerData::PlayerData - pick achievements.dat unconditionally
  //    (still valid on 2.1.25: lea / lea / test / cmovne / lea)
  p.push_back({"achievements.dat / achievements-modded.dat choice",
               {SearchMode_Search, 3, 0x48, 0x8d, 0x0d, SearchMode_Skip, 4,
                SearchMode_Search, 3, 0x48, 0x8d, 0x15, SearchMode_Skip, 4,
                SearchMode_Search, 9, 0x84, 0xC0, 0x48, 0x0f, 0x45, 0xd1, 0x49, 0x8d, 0x8d,
                SearchMode_EOF},
               {SearchMode_Skip, 16, SearchMode_Replace, 3, 0x90, 0x48, 0x8B, SearchMode_EOF}});

  // 6: PlayerData::PlayerData - never set the "achievements are modded" flag
  //    (still valid on 2.1.25)
  p.push_back({"achievementsAreModded flag",
               {SearchMode_Search, 1, 0xe8, SearchMode_Skip, 4, SearchMode_Search, 1, 0x34,
                SearchMode_Skip, 1, SearchMode_Search, 3, 0x41, 0x88, 0x85, SearchMode_Skip, 4,
                SearchMode_Search, 4, 0x48, 0x8d, 0x94, 0x24, SearchMode_EOF},
               {SearchMode_Skip, 5, SearchMode_Replace, 2, 0x30, 0xC0, SearchMode_EOF}});

  // --------------------------------------------------------------- 2.1.25
  // The three achievement-granting functions inline the mod test as
  //   mov  reg, [modList]
  //   cmp  byte [reg+3Eh], 0 / jz
  //   cmp  byte [reg+40h], 0 / jz
  //   cmp  byte [reg+41h], 0 / jz <refuse>
  // The trailing jump is the refusal. NOP it so the loop simply keeps going.

  // 2.1.25 #1 (file offset 0x1005266): short jz
  p.push_back({"2.1.25 1: achievement grant #1",
               {SearchMode_Search, 21,
                0x48, 0x8b, 0x08, 0x80, 0x79, 0x3e, 0x00, 0x74, 0x0c,
                0x80, 0x79, 0x40, 0x00, 0x74, 0x06, 0x80, 0x79, 0x41, 0x00,
                0x74, 0x2f, SearchMode_EOF},
               {SearchMode_Skip, 19, SearchMode_Replace, 2, 0x66, 0x90, SearchMode_EOF}});

  // 2.1.25 #2 (file offset 0x1005303): short jz
  p.push_back({"2.1.25 2: achievement grant #2",
               {SearchMode_Search, 21,
                0x48, 0x8b, 0x08, 0x80, 0x79, 0x3e, 0x00, 0x74, 0x0c,
                0x80, 0x79, 0x40, 0x00, 0x74, 0x06, 0x80, 0x79, 0x41, 0x00,
                0x74, 0x48, SearchMode_EOF},
               {SearchMode_Skip, 19, SearchMode_Replace, 2, 0x66, 0x90, SearchMode_EOF}});

  // 2.1.25 #3 (file offset 0x1006F46): near jz (0F 84)
  p.push_back({"2.1.25 3: achievement grant #3",
               {SearchMode_Search, 25,
                0x48, 0x8b, 0x01, 0x80, 0x78, 0x3e, 0x00, 0x74, 0x10,
                0x80, 0x78, 0x40, 0x00, 0x74, 0x0a, 0x80, 0x78, 0x41, 0x00,
                0x0f, 0x84, 0x3f, 0x01, 0x00, 0x00, SearchMode_EOF},
               {SearchMode_Skip, 19, SearchMode_Replace, 6,
                0x66, 0x0f, 0x1f, 0x44, 0x00, 0x00, SearchMode_EOF}});

  // 2.1.25 #4 (file offset 0x77C057): the achievement window's
  // "unofficial mods are enabled" banner. It does NOT read the modded flag,
  // it re-runs the mod test inline and jumps to the label-building block.
  p.push_back({"2.1.25 4: AchievementGUI modded banner",
               {SearchMode_Search, 21,
                0x48, 0x8b, 0x02, 0x80, 0x78, 0x3e, 0x00, 0x74, 0x0c,
                0x80, 0x78, 0x40, 0x00, 0x74, 0x06, 0x80, 0x78, 0x41, 0x00,
                0x74, 0x4d, SearchMode_EOF},
               {SearchMode_Skip, 19, SearchMode_Replace, 2, 0x66, 0x90, SearchMode_EOF}});

  // 2.1.25 #5: same two call sites as the generic entries above, duplicated
  // here so the build-specific pass stays self-contained on 2.1.25.
  p.push_back({"2.1.25 5: achievements.dat choice",
               {SearchMode_Search, 3, 0x48, 0x8d, 0x0d, SearchMode_Skip, 4,
                SearchMode_Search, 3, 0x48, 0x8d, 0x15, SearchMode_Skip, 4,
                SearchMode_Search, 9, 0x84, 0xC0, 0x48, 0x0f, 0x45, 0xd1, 0x49, 0x8d, 0x8d,
                SearchMode_EOF},
               {SearchMode_Skip, 16, SearchMode_Replace, 3, 0x90, 0x48, 0x8B, SearchMode_EOF}});

  // 2.1.25 #6: never set the "achievements are modded" flag
  p.push_back({"2.1.25 6: achievementsAreModded flag",
               {SearchMode_Search, 1, 0xe8, SearchMode_Skip, 4, SearchMode_Search, 1, 0x34,
                SearchMode_Skip, 1, SearchMode_Search, 3, 0x41, 0x88, 0x85, SearchMode_Skip, 4,
                SearchMode_Search, 4, 0x48, 0x8d, 0x94, 0x24, SearchMode_EOF},
               {SearchMode_Skip, 5, SearchMode_Replace, 2, 0x30, 0xC0, SearchMode_EOF}});

  return p;
}

static const char *wide_to_utf8(const wchar_t *w) {
  static char buf[1024];
  int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, buf, sizeof(buf), nullptr, nullptr);
  if (n <= 0) {
    buf[0] = 0;
  }
  return buf;
}

static void log_line(FILE *f, const char *fmt, ...) {
  if (!f) {
    return;
  }
  char buf[1024];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf_s(buf, sizeof(buf), _TRUNCATE, fmt, ap);
  va_end(ap);
  fputs(buf, f);
  fflush(f);
}

void do_patch(HMODULE base) {
  dprintf("do_patch called...\n");

  wchar_t szExePath[MAX_PATH];
  GetModuleFileName(nullptr, szExePath, MAX_PATH);
  dwprintf(L"szExePath: %s\n", szExePath);
  if (0 != _wcsicmp(wcsrchr(szExePath, L'\\'), L"\\factorio.exe")) {
    // Not my_target
    dwprintf(L"Is not my target: %s\n", wcsrchr(szExePath, L'\\') + 1);
    fflush(stdout);
    return;
  }

  // Write a small report next to the exe. Unlike the console this survives
  // when the game is started from Steam and no output is visible.
  FILE *log = nullptr;
  {
    wchar_t logPath[MAX_PATH];
    wcscpy_s(logPath, szExePath);
    wchar_t *p = wcsrchr(logPath, L'\\');
    if (p) {
      wcscpy_s(p + 1, MAX_PATH - (p - logPath) - 1, L"version_enabler.log");
      _wfopen_s(&log, logPath, L"wb");
    }
  }

  auto engine = new SnR_Engine::SnR_Engine(base);
  std::vector<PatchDef> patches = buildPatches();

  log_line(log, "Factorio Achievement Enabler (version.dll)\n");
  log_line(log, "exe: %s\n\n", wide_to_utf8(szExePath));

  // Two passes. The build-specific patterns ("2.1.25 ...") carry exact bytes
  // and are always tried first. Only when they do not all match do we fall
  // back to the generic patterns from v1.0.17, which are written for older
  // builds and could otherwise rewrite unrelated code on a newer one.
  std::vector<PatchDef> buildSpecific;
  std::vector<PatchDef> generic;
  for (size_t i = 0; i < patches.size(); i++) {
    if (strncmp(patches[i].name, "2.1.25", 6) == 0) {
      buildSpecific.push_back(patches[i]);
    } else {
      generic.push_back(patches[i]);
    }
  }

  int applied = 0;
  int missed = 0;
  int specificDone = 0;
  std::string notMatched;

  for (size_t i = 0; i < buildSpecific.size(); i++) {
    PatchDef &d = buildSpecific[i];
    uint n = engine->doSearchAndReplace(d.search.data(), d.patch.data());
    if (n == 0) {
      notMatched += d.name;
      notMatched += "; ";
      missed++;
    } else {
      log_line(log, "  patched %u location(s): %s\n", n, d.name);
      applied++;
      specificDone++;
    }
  }

  if (specificDone < (int)buildSpecific.size()) {
    log_line(log, "  (build-specific patterns incomplete, trying generic set)\n");
    for (size_t i = 0; i < generic.size(); i++) {
      PatchDef &d = generic[i];
      uint n = engine->doSearchAndReplace(d.search.data(), d.patch.data());
      if (n == 0) {
        notMatched += d.name;
        notMatched += "; ";
        missed++;
      } else {
        log_line(log, "  patched %u location(s): %s\n", n, d.name);
        applied++;
      }
    }
  } else {
    missed += (int)generic.size();
    log_line(log, "  (generic v1.0.17 patterns skipped: build-specific set is complete)\n");
  }

  log_line(log, "\nSummary: %d pattern group(s) applied.\n", applied);
  if (!notMatched.empty()) {
    log_line(log, "No match: %s\n", notMatched.c_str());
  }
  if (applied == 0) {
    log_line(log, "!! No pattern matched. This exe version is not supported.\n");
  } else {
    log_line(log, "Done.\n");
  }
  if (log) {
    fclose(log);
  }
  fflush(stdout);
}