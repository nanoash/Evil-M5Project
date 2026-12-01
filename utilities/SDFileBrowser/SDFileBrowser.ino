// General-purpose, read-only SD browser for M5Stack Cardputer ADV.
// Arduino IDE: open this sketch; select Cardputer ADV; install M5Cardputer.
// Keys: j/k move, Enter open directory, Backspace or h parent,
// f cycle extension filter, r refresh. No networking or file modifications.
#include <M5Cardputer.h>
#include <SPI.h>
#include <SD.h>
#include <algorithm>
#include <vector>

struct Entry {
  String name;
  bool directory;
  size_t bytes;
};
static std::vector<Entry> entries;
static String cwd = "/";
static const char* filters[] = {"", ".txt", ".md", ".html", ".json", ".csv", ".bin"};
static constexpr size_t filterCount = sizeof(filters)/sizeof(filters[0]);
static constexpr size_t maxEntries = 512;
static constexpr size_t rows = 7;
static size_t filterIndex = 0, selected = 0, first = 0;
static bool mounted = false, overflowed = false;
static String status;

String leafName(String path) {
  while (path.endsWith("/") && path.length() > 1) path.remove(path.length()-1);
  int slash = path.lastIndexOf('/');
  return slash >= 0 ? path.substring(slash + 1) : path;
}
String childPath(const String& name) {
  return cwd == "/" ? String("/") + name : cwd + "/" + name;
}
String parentPath(const String& path) {
  int slash = path.lastIndexOf('/');
  return slash <= 0 ? String("/") : path.substring(0, slash);
}
String clip(const String& s, size_t n) {
  return s.length() <= n ? s : s.substring(0, n-3) + "...";
}
void loadDirectory() {
  entries.clear(); selected = first = 0; overflowed = false; status = "";
  if (!mounted) { status = "SD not mounted; r to retry"; return; }
  File dir = SD.open(cwd.c_str(), FILE_READ);
  if (!dir || !dir.isDirectory()) {
    if (dir) dir.close();
    status = "Cannot open directory";
    return;
  }
  for (File file = dir.openNextFile(); file; file = dir.openNextFile()) {
    String name = leafName(String(file.name()));
    bool isDir = file.isDirectory();
    String lower = name; lower.toLowerCase();
    if (name.length() && name != "." && name != ".." &&
        (isDir || filterIndex == 0 || lower.endsWith(filters[filterIndex]))) {
      if (entries.size() == maxEntries) {
        overflowed = true;
        file.close();
        break;
      }
      entries.push_back({name, isDir, isDir ? 0u : file.size()});
    }
    file.close();
  }
  dir.close();
  std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
    if (a.directory != b.directory) return a.directory;
    int c = a.name.compareTo(b.name);
    String al = a.name, bl = b.name;
    al.toLowerCase(); bl.toLowerCase();
    int folded = al.compareTo(bl);
    return folded != 0 ? folded < 0 : c < 0;
  });
}
void draw() {
  auto& d = M5Cardputer.Display;
  d.fillScreen(TFT_BLACK); d.setTextSize(1);
  d.setTextColor(TFT_WHITE, TFT_BLACK);
  d.setCursor(2, 2); d.print(clip(cwd, 38));
  d.setCursor(2, 13); d.printf("Filter: %s   %u%s", filterIndex ? filters[filterIndex] : "All",
    (unsigned)entries.size(), overflowed ? "+" : "");
  if (selected < first) first = selected;
  if (selected >= first + rows) first = selected - rows + 1;
  for (size_t row = 0; row < rows && first + row < entries.size(); ++row) {
    size_t i = first + row;
    const Entry& e = entries[i];
    int y = 25 + row * 12;
    if (i == selected) d.fillRect(0, y-1, 240, 12, TFT_NAVY);
    d.setTextColor(e.directory ? TFT_CYAN : TFT_WHITE, i == selected ? TFT_NAVY : TFT_BLACK);
    d.setCursor(2, y);
    d.print(e.directory ? "[D] " : "    ");
    d.print(clip(e.name, 34));
  }
  d.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  d.setCursor(2, 110);
  if (status.length()) d.print(clip(status, 38));
  else if (overflowed) d.print("Limit 512; narrow with f");
  else if (entries.empty()) d.print("Empty / no matching files");
  else if (entries[selected].directory) d.print("Enter: open folder");
  else d.printf("%lu bytes", (unsigned long)entries[selected].bytes);
  d.setCursor(2, 123); d.print("j/k move  h up  f filter  r refresh");
}
void setup() {
  auto cfg = M5.config();
  M5Cardputer.begin(cfg, true);
  M5Cardputer.Display.setRotation(1);
  SPI.begin(40, 39, 14, 12);
  mounted = SD.begin(12, SPI, 10000000);
  loadDirectory(); draw();
}
void loop() {
  M5Cardputer.update();
  if (!M5Cardputer.Keyboard.isChange() || !M5Cardputer.Keyboard.isPressed()) {
    delay(10); return;
  }
  auto keys = M5Cardputer.Keyboard.keysState();
  bool changed = false;
  if (keys.del) {
    cwd = parentPath(cwd); loadDirectory(); changed = true;
  } else if (keys.enter && !entries.empty() && entries[selected].directory) {
    cwd = childPath(entries[selected].name); loadDirectory(); changed = true;
  } else {
    for (char key : keys.word) {
      switch (key) {
        case 'j': if (selected + 1 < entries.size()) ++selected; changed = true; break;
        case 'k': if (selected > 0) --selected; changed = true; break;
        case 'h': cwd = parentPath(cwd); loadDirectory(); changed = true; break;
        case 'f': filterIndex = (filterIndex + 1) % filterCount; loadDirectory(); changed = true; break;
        case 'r':
          if (!mounted) mounted = SD.begin(12, SPI, 10000000);
          loadDirectory(); changed = true; break;
      }
    }
  }
  if (changed) draw();
}
