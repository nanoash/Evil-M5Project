#include <M5Cardputer.h>
#include <SPI.h>
#include <SD.h>
#include <algorithm>
#include <vector>

struct Entry {
  String name;
  String path;
  bool directory;
  size_t bytes;
};
static std::vector<Entry> entries;
static String folder = "/";
static String query;
static String notice;
static int selected = 0;
static int top = 0;
static bool filterMode = false;
static bool detailMode = false;
static bool mounted = false;
static bool truncated = false;
static constexpr int ROWS = 6;
static constexpr size_t LIMIT = 256;

static String lower(String s) {
  s.toLowerCase();
  return s;
}
static String clip(const String& s, size_t n) {
  return s.length() <= n ? s : s.substring(0, n - 3) + "...";
}
static String parentOf(const String& p) {
  int i = p.lastIndexOf('/');
  return i <= 0 ? String("/") : p.substring(0, i);
}
static void refresh() {
  entries.clear();
  selected = top = 0;
  truncated = false;
  notice = "";
  if (!mounted) { notice = "SD unavailable"; return; }
  File dir = SD.open(folder.c_str(), FILE_READ);
  if (!dir || !dir.isDirectory()) {
    notice = "Cannot open folder";
    if (dir) dir.close();
    return;
  }
  String needle = lower(query);
  while (true) {
    File f = dir.openNextFile();
    if (!f) break;
    String name = f.name();
    int slash = name.lastIndexOf('/');
    if (slash >= 0) name = name.substring(slash + 1);
    bool isDir = f.isDirectory();
    if (name.length() && (isDir || !needle.length() ||
                          lower(name).indexOf(needle) >= 0)) {
      if (entries.size() >= LIMIT) {
        truncated = true;
        f.close();
        break;
      }
      String path = folder == "/" ? "/" + name : folder + "/" + name;
      entries.push_back({name, path, isDir, f.size()});
    }
    f.close();
  }
  dir.close();
  std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
    if (a.directory != b.directory) return a.directory;
    return a.name.compareToIgnoreCase(b.name) < 0;
  });
}
static void paint() {
  auto& d = M5Cardputer.Display;
  d.fillScreen(TFT_BLACK);
  d.setTextSize(1);
  d.setTextColor(TFT_CYAN, TFT_BLACK);
  d.setCursor(4, 3);
  d.print(clip(folder, 38));
  d.setTextColor(TFT_WHITE, TFT_BLACK);
  d.setCursor(4, 16);
  if (filterMode) {
    d.print("Filter: " + clip(query, 28) + "_");
  } else if (notice.length()) {
    d.print(clip(notice, 38));
  } else {
    d.print(query.length() ? "Filter: " + clip(query, 28) : "SD browser (read only)");
  }
  if (detailMode && selected >= 0 && selected < (int)entries.size()) {
    const Entry& e = entries[selected];
    d.setCursor(4, 40);
    d.print(clip(e.name, 38));
    d.setCursor(4, 56);
    d.printf("%lu bytes", (unsigned long)e.bytes);
    d.setCursor(4, 78);
    d.print("File is not opened or executed.");
  } else if (entries.empty()) {
    d.setCursor(4, 46);
    d.print("No matching entries");
  } else {
    for (int i = 0; i < ROWS && top + i < (int)entries.size(); ++i) {
      int idx = top + i;
      int y = 30 + i * 13;
      bool active = idx == selected;
      if (active) d.fillRect(0, y - 1, d.width(), 12, TFT_DARKGREY);
      d.setCursor(4, y);
      d.setTextColor(entries[idx].directory ? TFT_YELLOW : TFT_WHITE,
                     active ? TFT_DARKGREY : TFT_BLACK);
      d.print(clip((entries[idx].directory ? "[D] " : "    ") +
                   entries[idx].name, 38));
    }
  }
  d.setTextColor(TFT_CYAN, TFT_BLACK);
  d.setCursor(4, 111);
  d.print(truncated ? "256 limit; filter to narrow files" :
          String(entries.size()) + " entries");
  d.setCursor(4, 124);
  d.print(filterMode ? "Enter=apply Del=erase" :
          detailMode ? "Del=back" : "J/K move Enter open Del up F find");
}
static void moveSelection(int delta) {
  if (entries.empty()) return;
  selected = std::max(0, std::min(selected + delta, (int)entries.size() - 1));
  if (selected < top) top = selected;
  if (selected >= top + ROWS) top = selected - ROWS + 1;
}
void setup() {
  auto cfg = M5.config();
  M5Cardputer.begin(cfg, true);
  M5Cardputer.Display.setRotation(1);
  SPI.begin(40, 39, 14, 12);
  mounted = SD.begin(12, SPI, 25000000) && SD.cardType() != CARD_NONE;
  refresh();
  paint();
}
void loop() {
  M5Cardputer.update();
  if (!M5Cardputer.Keyboard.isChange() || !M5Cardputer.Keyboard.isPressed()) {
    delay(10);
    return;
  }
  auto keys = M5Cardputer.Keyboard.keysState();
  if (filterMode) {
    if (keys.del && query.length()) query.remove(query.length() - 1);
    for (char c : keys.word) {
      if (c >= 32 && c <= 126 && query.length() < 60) query += c;
    }
    if (keys.enter) { filterMode = false; refresh(); }
  } else if (detailMode) {
    if (keys.del || keys.enter) detailMode = false;
  } else if (keys.del) {
    folder = parentOf(folder);
    refresh();
  } else if (keys.enter && !entries.empty()) {
    if (entries[selected].directory) {
      folder = entries[selected].path;
      refresh();
    } else {
      detailMode = true;
    }
  } else {
    for (char c : keys.word) {
      if (c == 'j' || c == 'J') moveSelection(1);
      else if (c == 'k' || c == 'K') moveSelection(-1);
      else if (c == 'f' || c == 'F') { filterMode = true; break; }
      else if (c == 'r' || c == 'R') refresh();
    }
  }
  paint();
}
