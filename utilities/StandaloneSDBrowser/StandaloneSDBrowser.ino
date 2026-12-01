// Standalone read-only SD browser for M5Stack Cardputer ADV.
// This sketch does not integrate with the parent firmware or start network services.
#include <M5Cardputer.h>
#include <SPI.h>
#include <SD.h>
#include <algorithm>
#include <vector>

struct Entry { String name; bool dir; size_t size; };
static std::vector<Entry> items;
static const size_t MAX_ENTRIES = 256;
static String cwd = "/";
static int selected = 0;
static bool truncated = false;
static bool details = false;
static bool editing = false;
static String filter;
static String draft;
static bool mounted = false;
static int firstVisible = 0;
static String errorText;
static const int ROWS = 6;

static String joinPath(const String& parent, const String& name) {
  return parent == "/" ? "/" + name : parent + "/" + name;
}
static String tail(const String& path, unsigned int width) {
  return path.length() <= width ? path : "..." + path.substring(path.length() - width + 3);
}
static String basenameOf(const String& path) {
  return path.substring(path.lastIndexOf('/') + 1);
}
static void loadDirectory() {
  items.clear();
  selected = 0;
  firstVisible = 0;
  details = false;
  truncated = false;
  errorText = "";
  if (!mounted) { errorText = "SD mount failed: R retry"; return; }
  File root = SD.open(cwd.c_str(), FILE_READ);
  if (!root || !root.isDirectory()) {
    errorText = "Cannot open directory";
    if (root) root.close();
    return;
  }
  for (File f = root.openNextFile(); f; f = root.openNextFile()) {
    String name = basenameOf(String(f.name()));
    String lowerName = name;
    lowerName.toLowerCase();
    bool match = filter.length() == 0 || f.isDirectory() || lowerName.indexOf(filter) >= 0;
    if (match && name.length() && name != "." && name != "..") {
      if (items.size() >= MAX_ENTRIES) { truncated = true; f.close(); break; }
      items.push_back({name, f.isDirectory(), f.size()});
    }
    f.close();
  }
  root.close();
  std::sort(items.begin(), items.end(), [](const Entry& a, const Entry& b) {
    if (a.dir != b.dir) return a.dir;
    String x = a.name, y = b.name;
    x.toLowerCase(); y.toLowerCase();
    int order = x.compareTo(y);
    return order ? order < 0 : a.name.compareTo(b.name) < 0;
  });
}
static void draw() {
  auto& d = M5Cardputer.Display;
  d.fillScreen(TFT_BLACK);
  d.setTextSize(1);
  d.setTextColor(TFT_CYAN, TFT_BLACK);
  d.setCursor(3, 3);
  d.print(tail(cwd, 38));
  d.drawFastHLine(0, 15, d.width(), TFT_DARKGREY);
  if (editing) {
    d.setTextColor(TFT_WHITE); d.setCursor(3, 25); d.print("Filter by name or extension:");
    d.setCursor(3, 43); d.print(tail(draft, 38));
    d.setCursor(3, 65); d.print("Enter apply, Esc cancel");
    d.setCursor(3, 80); d.print("Empty = all files");
  } else if (errorText.length()) {
    d.setTextColor(TFT_WHITE);
    d.setCursor(3, 25); d.print(errorText);
  } else if (details && !items.empty()) {
    const Entry& e = items[selected];
    d.setTextColor(TFT_WHITE);
    d.setCursor(3, 24); d.print(tail(e.name, 38));
    d.setCursor(3, 42); d.print(e.dir ? "Directory" : "File");
    d.setCursor(3, 60); d.printf("Size: %lu bytes", (unsigned long)e.size);
    d.setCursor(3, 78); d.print(tail(joinPath(cwd, e.name), 38));
  } else if (items.empty()) {
    d.setTextColor(TFT_WHITE); d.setCursor(3, 25); d.print("(Empty folder)");
  } else {
    if (selected < firstVisible) firstVisible = selected;
    if (selected >= firstVisible + ROWS) firstVisible = selected - ROWS + 1;
    int first = firstVisible;
    for (int row = 0; row < ROWS && first + row < (int)items.size(); ++row) {
      int index = first + row, y = 18 + row * 15;
      bool active = index == selected;
      uint16_t bg = active ? TFT_NAVY : TFT_BLACK;
      d.fillRect(0, y, d.width(), 14, bg);
      d.setTextColor(items[index].dir ? TFT_YELLOW : TFT_WHITE, bg);
      d.setCursor(3, y + 2);
      d.print(items[index].dir ? "[D] " : "    ");
      d.print(tail(items[index].name, 34));
    }
  }
  d.setTextColor(TFT_CYAN, TFT_BLACK);
  d.setCursor(3, 111);
  d.printf("%d/%d%s", items.empty() ? 0 : selected + 1,
           (int)items.size(), truncated ? " (limit)" : "");
  if (filter.length()) { d.print(" F:"); d.print(tail(filter, 16)); }
  d.setCursor(3, 124); d.print("W/S Move Enter Open Del Back F Filter");
}
void setup() {
  auto cfg = M5.config();
  M5Cardputer.begin(cfg, true);
  M5Cardputer.Display.setRotation(1);
  SPI.begin(40, 39, 14, 12);
  mounted = SD.begin(12, SPI, 10000000);
  loadDirectory();
  draw();
}
void loop() {
  M5Cardputer.update();
  if (!M5Cardputer.Keyboard.isChange() || !M5Cardputer.Keyboard.isPressed()) {
    delay(15);
    return;
  }
  auto& k = M5Cardputer.Keyboard.keysState();
  if (editing) {
    if (k.esc) editing = false;
    else if (k.enter) {
      filter = draft; filter.toLowerCase(); editing = false; loadDirectory();
    } else {
      if ((k.backspace || k.del) && draft.length()) draft.remove(draft.length() - 1);
      for (char c : k.word) if (c >= 32 && c <= 126 && draft.length() < 48) draft += c;
      if (k.space && draft.length() < 48 && (k.word.empty() || k.word.back() != ' ')) draft += ' ';
    }
    draw(); return;
  }
  if (k.backspace || k.del || k.esc) {
    if (details) details = false;
    else if (cwd != "/") {
      int slash = cwd.lastIndexOf('/');
      cwd = slash <= 0 ? "/" : cwd.substring(0, slash);
      loadDirectory();
    }
  } else if (k.enter && !items.empty()) {
    if (details) details = false;
    else if (items[selected].dir) {
      cwd = joinPath(cwd, items[selected].name);
      loadDirectory();
    } else details = true;
  } else {
    int delta = k.up ? -1 : k.down ? 1 : 0;
    for (char c : k.word) {
      if (c == 'w' || c == 'W') delta = -1;
      if (c == 's' || c == 'S') delta = 1;
      if (c == 'f' || c == 'F') { editing = true; draft = filter; break; }
      if (c == 'r' || c == 'R') {
        SD.end(); mounted = SD.begin(12, SPI, 10000000); loadDirectory();
      }
    }
    if (!details && !items.empty())
      selected = std::max(0, std::min((int)items.size() - 1, selected + delta));
  }
  draw();
}
