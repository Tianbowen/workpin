#define UNICODE
#define _UNICODE
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#define _WIN32_IE 0x0A00

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <uxtheme.h>

#include <algorithm>
#include <cstdint>
#include <cwchar>
#include <cwctype>
#include <string>
#include <vector>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "uxtheme.lib")
#pragma comment(lib, "advapi32.lib")

namespace {

constexpr COLORREF kBg = RGB(0xF7, 0xF6, 0xF3);
constexpr COLORREF kText = RGB(0x1F, 0x1F, 0x1F);
constexpr COLORREF kMuted = RGB(0x6B, 0x6B, 0x6B);
constexpr COLORREF kLine = RGB(0xE4, 0xE1, 0xDA);
constexpr COLORREF kWhite = RGB(0xFF, 0xFF, 0xFF);
constexpr COLORREF kSel = RGB(0xEB, 0xE8, 0xE1);
constexpr COLORREF kHover = RGB(0xF1, 0xEF, 0xEA);
constexpr COLORREF kDoing = RGB(0x2F, 0x6F, 0xED);
constexpr COLORREF kPaused = RGB(0xE0, 0xA1, 0x00);
constexpr COLORREF kDone = RGB(0x2E, 0x9B, 0x57);
constexpr COLORREF kChange = RGB(0xC4, 0x5C, 0x26);
constexpr UINT WM_TRAY = WM_APP + 1;
constexpr UINT kTrayId = 1;

enum class Kind : uint8_t { Theme, Project, Work };
enum class Status : uint8_t { Doing, Paused, Done };
enum class Filter : uint8_t { All, Open, Doing, Paused, Done, Changed };
enum class Lang : uint8_t { Zh, En };

enum StrId : int {
  StrApp, StrPin, StrLock, StrLang, StrSearch,
  StrAll, StrOpen, StrDoing, StrPaused, StrDone, StrChanged,
  StrAdd, StrRename, StrDelete, StrCopy,
  StrAddTheme, StrCollapseAll, StrExpandAll, StrEmpty, StrNoMatch,
  StrTitle, StrBody, StrFolder, StrOpenFolder, StrChooseFolder, StrSelect,
  StrConfirmMsg, StrCancel,
  StrNewTheme, StrNewProject, StrNewWork,
  StrDoneSection, StrUntitled,
  StrShow, StrStartup, StrExit,
  StrCount
};

const wchar_t* kStr[2][StrCount] = {
  {
    L"workpin", L"置顶", L"锁定", L"中文", L"搜索",
    L"全部", L"未完成", L"进行中", L"暂停", L"完成", L"有变更",
    L"添加子项", L"重命名", L"删除", L"复制标题",
    L"添加主题", L"全部折叠", L"全部展开", L"还没有主题", L"没有符合条件的条目",
    L"标题", L"正文", L"文件夹", L"打开文件夹", L"选择文件夹", L"选择一项以查看和编辑",
    L"此项包含子项，确定删除？", L"取消",
    L"新主题", L"新项目", L"新工作",
    L"完成 (%d)", L"无标题",
    L"显示", L"开机自启", L"退出",
  },
  {
    L"workpin", L"Pin", L"Lock", L"English", L"Search",
    L"All", L"Open", L"Doing", L"Paused", L"Done", L"Changed",
    L"Add child", L"Rename", L"Delete", L"Copy title",
    L"Add theme", L"Collapse all", L"Expand all", L"No themes yet", L"Nothing matches",
    L"Title", L"Notes", L"Folder", L"Open folder", L"Choose folder", L"Select an item to view and edit",
    L"This item has children. Delete it?", L"Cancel",
    L"New theme", L"New project", L"New work",
    L"Done (%d)", L"Untitled",
    L"Show", L"Start with Windows", L"Exit",
  },
};

struct Node {
  uint32_t id = 0;
  uint32_t parent = 0;
  int32_t sort = 0;
  Kind kind = Kind::Theme;
  Status status = Status::Doing;
  bool collapsed = false;
  uint64_t updated = 0;
  uint64_t viewed = 0;
  std::wstring title;
  std::wstring body;
  std::wstring folder;
  bool show = false;
};

enum class RowType : uint8_t { Node, DoneHead };

struct Row {
  RowType type = RowType::Node;
  uint32_t id = 0;
  int depth = 0;
  int doneCount = 0;
};

enum class HitKind : uint8_t {
  None, Row, Title, Arrow, Status, Add, Rename, Del, Head,
  Empty, LangBtn, FilterBtn, PinBtn, LockBtn, NewTheme, CollapseAll, ExpandAll, Folder, FolderBtn
};

struct Hit {
  HitKind kind = HitKind::None;
  int row = -1;
  uint32_t id = 0;
};

struct Geom {
  RECT row{};
  RECT arrow{};
  RECT status{};
  RECT title{};
  RECT count{};
  RECT add{};
  RECT ren{};
  RECT del{};
  RECT dot{};
  RECT folder{};
  bool hasFolder = false;
  bool hasArrow = false;
  bool hasAdd = false;
  bool changed = false;
  int countN = 0;
};

struct Layout {
  RECT pin{};
  RECT lock{};
  RECT addTheme{};
  RECT collapseAll{};
  RECT expandAll{};
  RECT lang{};
  RECT search{};
  RECT filter{};
  RECT emptyBtn{};
  RECT titleLbl{};
  RECT titleEd{};
  RECT folderLbl{};
  RECT folderEd{};
  RECT folderBtn{};
  RECT bodyLbl{};
  RECT bodyEd{};
  RECT scroll{};
  int treeTop = 0;
  int treeBot = 0;
  int treeRight = 0;
  int detailTop = 0;
  bool needSb = false;
};

struct ModalState {
  HWND hwnd = nullptr;
  bool alive = false;
  bool yes = false;
};

struct App {
  HINSTANCE inst = nullptr;
  HWND hwnd = nullptr;
  HWND search = nullptr;
  HWND titleEd = nullptr;
  HWND folderEd = nullptr;
  HWND bodyEd = nullptr;
  HWND renameEd = nullptr;
  HWND scroll = nullptr;
  HWND tip = nullptr;
  bool tipOn = false;
  HFONT font = nullptr;
  HBRUSH brBg = nullptr;
  HBRUSH brWhite = nullptr;
  HBRUSH brSel = nullptr;
  HBRUSH brHover = nullptr;
  HBRUSH brLine = nullptr;
  HBRUSH brMuted = nullptr;
  HBRUSH brDoing = nullptr;
  HBRUSH brPaused = nullptr;
  HBRUSH brDone = nullptr;
  HBRUSH brChange = nullptr;
  HPEN penLine = nullptr;
  HPEN penAccent = nullptr;
  HPEN penNull = nullptr;
  HPEN penMuted = nullptr;
  HPEN penText = nullptr;
  HPEN penOn = nullptr;
  HPEN penWhite = nullptr;
  HDC mem = nullptr;
  HBITMAP bmp = nullptr;
  HBITMAP stockBmp = nullptr;
  int memW = 0;
  int memH = 0;
  int dpi = 96;

  Lang lang = Lang::Zh;
  bool topmost = false;
  bool locked = false;
  bool startup = true;
  bool startupInFile = false;
  bool quit = false;
  bool trayOn = false;
  HICON trayIcon = nullptr;
  bool allowGeom = false;
  Filter filter = Filter::All;
  std::wstring query;
  std::wstring queryFold;

  std::vector<Node> nodes;
  std::vector<Row> rows;
  std::vector<uint32_t> doneOpen;
  std::vector<Node> undo;
  uint32_t maxId = 0;
  uint32_t sel = 0;
  int cursor = -1;
  int scrollY = 0;
  int hotRow = -1;
  Hit hot{};
  bool tracking = false;
  bool suppress = false;
  bool committing = false;
  bool inSelect = false;
  bool inRename = false;
  bool renameCancel = false;
  uint32_t renameId = 0;

  bool dragging = false;
  bool dragMoved = false;
  uint32_t dragId = 0;
  int dragGap = -1;
  int dragMarkY = -1;
  POINT dragPt{};

  std::wstring dir;
  std::wstring file;
  std::wstring tmp;
  std::wstring bak;
  int winX = 0;
  int winY = 0;
  int winW = 420;
  int winH = 720;
  bool hasRect = false;
  bool ready = false;
  Layout lay{};
  std::vector<std::pair<uint32_t, int>> counts;
};

App g;
ModalState* gModal = nullptr;

int S(int px) { return MulDiv(px, g.dpi, 96); }
int Max(int a, int b) { return a > b ? a : b; }

RECT R(int x, int y, int w, int h) {
  RECT r{x, y, x + w, y + h};
  return r;
}

const wchar_t* Tr(StrId id) { return kStr[static_cast<int>(g.lang)][id]; }

uint64_t NowMs() {
  FILETIME ft{};
  GetSystemTimeAsFileTime(&ft);
  ULARGE_INTEGER u{};
  u.LowPart = ft.dwLowDateTime;
  u.HighPart = ft.dwHighDateTime;
  return u.QuadPart / 10000ULL - 11644473600000ULL;
}

std::wstring Trim(std::wstring s) {
  size_t a = 0;
  while (a < s.size() && iswspace(s[a])) ++a;
  size_t b = s.size();
  while (b > a && iswspace(s[b - 1])) --b;
  return s.substr(a, b - a);
}

std::wstring Fold(const std::wstring& s) {
  if (s.empty()) return {};
  std::wstring o(s.size(), L'\0');
  int n = LCMapStringW(LOCALE_USER_DEFAULT, LCMAP_LOWERCASE, s.c_str(),
                       static_cast<int>(s.size()), o.data(), static_cast<int>(o.size()));
  if (n <= 0) return s;
  o.resize(static_cast<size_t>(n));
  return o;
}

std::wstring GetWinText(HWND h) {
  int n = GetWindowTextLengthW(h);
  if (n <= 0) return {};
  std::wstring s(static_cast<size_t>(n), L' ');
  GetWindowTextW(h, s.data(), n + 1);
  return s;
}

int TextW(HDC dc, const wchar_t* s) {
  if (!s || !*s) return 0;
  SIZE sz{};
  GetTextExtentPoint32W(dc, s, static_cast<int>(wcslen(s)), &sz);
  return sz.cx;
}

std::wstring Escape(const std::wstring& s) {
  std::wstring o;
  o.reserve(s.size());
  for (wchar_t c : s) {
    if (c == L'\\') o += L"\\\\";
    else if (c == L'\n') o += L"\\n";
    else if (c == L'\r') continue;
    else o.push_back(c);
  }
  return o;
}

std::wstring Unescape(const std::wstring& s) {
  std::wstring o;
  o.reserve(s.size());
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] == L'\\' && i + 1 < s.size()) {
      wchar_t n = s[++i];
      if (n == L'n') o.push_back(L'\n');
      else if (n == L'\\') o.push_back(L'\\');
      else {
        o.push_back(L'\\');
        o.push_back(n);
      }
    } else {
      o.push_back(s[i]);
    }
  }
  return o;
}

std::wstring ToCrlf(const std::wstring& s) {
  std::wstring o;
  o.reserve(s.size() + 8);
  for (wchar_t c : s) {
    if (c == L'\n') o += L"\r\n";
    else if (c != L'\r') o.push_back(c);
  }
  return o;
}

std::wstring FromCrlf(const std::wstring& s) {
  std::wstring o;
  o.reserve(s.size());
  for (wchar_t c : s) {
    if (c != L'\r') o.push_back(c);
  }
  return o;
}

std::wstring Utf8ToWide(const std::string& bytes) {
  if (bytes.empty()) return {};
  const char* p = bytes.data();
  int n = static_cast<int>(bytes.size());
  if (n >= 3 && static_cast<unsigned char>(p[0]) == 0xEF &&
      static_cast<unsigned char>(p[1]) == 0xBB &&
      static_cast<unsigned char>(p[2]) == 0xBF) {
    p += 3;
    n -= 3;
  }
  if (n <= 0) return {};
  int w = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, p, n, nullptr, 0);
  UINT cp = CP_UTF8;
  DWORD flags = MB_ERR_INVALID_CHARS;
  if (w <= 0) {
    cp = CP_ACP;
    flags = 0;
    w = MultiByteToWideChar(cp, flags, p, n, nullptr, 0);
  }
  if (w <= 0) return {};
  std::wstring s(static_cast<size_t>(w), L'\0');
  MultiByteToWideChar(cp, flags, p, n, s.data(), w);
  return s;
}

std::string WideToUtf8(const std::wstring& s) {
  if (s.empty()) return {};
  int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()),
                              nullptr, 0, nullptr, nullptr);
  if (n <= 0) return {};
  std::string o(static_cast<size_t>(n), '\0');
  WideCharToMultiByte(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()),
                      o.data(), n, nullptr, nullptr);
  return o;
}

bool WriteBytes(const std::wstring& path, const std::string& bytes) {
  HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                         FILE_ATTRIBUTE_NORMAL, nullptr);
  if (h == INVALID_HANDLE_VALUE) return false;
  DWORD wr = 0;
  BOOL ok = TRUE;
  size_t off = 0;
  while (off < bytes.size()) {
    DWORD chunk = static_cast<DWORD>(std::min<size_t>(bytes.size() - off, 1 << 20));
    ok = WriteFile(h, bytes.data() + off, chunk, &wr, nullptr);
    if (!ok || wr == 0) break;
    off += wr;
  }
  FlushFileBuffers(h);
  CloseHandle(h);
  return ok && off == bytes.size();
}

Node* Find(uint32_t id) {
  if (!id) return nullptr;
  for (auto& n : g.nodes) {
    if (n.id == id) return &n;
  }
  return nullptr;
}

bool HasChild(uint32_t id) {
  for (const auto& n : g.nodes) {
    if (n.parent == id) return true;
  }
  return false;
}

std::vector<Node*> ChildrenOf(uint32_t parent) {
  std::vector<Node*> v;
  for (auto& n : g.nodes) {
    if (n.parent == parent) v.push_back(&n);
  }
  std::sort(v.begin(), v.end(), [](const Node* a, const Node* b) {
    bool ad = a->status == Status::Done;
    bool bd = b->status == Status::Done;
    if (ad != bd) return !ad;
    if (a->sort != b->sort) return a->sort < b->sort;
    return a->id < b->id;
  });
  return v;
}

int CountIncomplete(uint32_t id, int depth = 0) {
  if (depth > 32) return 0;
  int c = 0;
  for (const auto& n : g.nodes) {
    if (n.parent != id) continue;
    if (n.status != Status::Done) ++c;
    c += CountIncomplete(n.id, depth + 1);
  }
  return c;
}

int CachedCount(uint32_t id) {
  for (const auto& p : g.counts) {
    if (p.first == id) return p.second;
  }
  return 0;
}

const wchar_t* StatusText(Status s) {
  if (s == Status::Paused) return Tr(StrPaused);
  if (s == Status::Done) return Tr(StrDone);
  return Tr(StrDoing);
}

COLORREF StatusColor(Status s) {
  if (s == Status::Paused) return kPaused;
  if (s == Status::Done) return kDone;
  return kDoing;
}

HBRUSH StatusBrush(Status s) {
  if (s == Status::Paused) return g.brPaused;
  if (s == Status::Done) return g.brDone;
  return g.brDoing;
}

bool DoneIsOpen(uint32_t parent) {
  return std::find(g.doneOpen.begin(), g.doneOpen.end(), parent) != g.doneOpen.end();
}

void OpenDone(uint32_t parent) {
  if (!DoneIsOpen(parent)) g.doneOpen.push_back(parent);
}

bool SelfMatch(const Node* n) {
  if (!g.queryFold.empty()) {
    std::wstring title = Fold(n->title);
    std::wstring body = Fold(n->body);
    if (title.find(g.queryFold) == std::wstring::npos &&
        body.find(g.queryFold) == std::wstring::npos) {
      return false;
    }
  }
  switch (g.filter) {
    case Filter::All: return true;
    case Filter::Open: return n->status != Status::Done;
    case Filter::Doing: return n->status == Status::Doing;
    case Filter::Paused: return n->status == Status::Paused;
    case Filter::Done: return n->status == Status::Done;
    case Filter::Changed: return n->updated > n->viewed;
  }
  return true;
}

bool MarkVisible(uint32_t parent) {
  bool any = false;
  auto kids = ChildrenOf(parent);
  for (Node* n : kids) {
    bool child = MarkVisible(n->id);
    bool self = SelfMatch(n);
    n->show = self || child;
    any = any || n->show;
  }
  return any;
}

void Emit(uint32_t parent, int depth) {
  for (Node* n : ChildrenOf(parent)) {
    if (!n->show) continue;
    g.rows.push_back(Row{RowType::Node, n->id, depth, 0});
    if (!n->collapsed) Emit(n->id, depth + 1);
  }
}

void SyncCursor() {
  g.cursor = -1;
  for (int i = 0; i < static_cast<int>(g.rows.size()); ++i) {
    if (g.rows[i].type == RowType::Node && g.rows[i].id == g.sel) {
      g.cursor = i;
      return;
    }
  }
}

void Rebuild() {
  g.rows.clear();
  for (auto& n : g.nodes) n.show = false;
  MarkVisible(0);
  Emit(0, 0);
  g.counts.clear();
  for (const auto& n : g.nodes) {
    if (n.kind == Kind::Work) continue;
    g.counts.push_back({n.id, CountIncomplete(n.id)});
  }
  SyncCursor();
}

void ExpandStartup() {
  std::vector<uint32_t> seeds;
  for (const auto& n : g.nodes) {
    if (n.status == Status::Doing || n.updated > n.viewed) seeds.push_back(n.id);
  }
  for (uint32_t id : seeds) {
    uint32_t cur = id;
    int guard = 0;
    while (cur && guard++ < 32) {
      Node* n = Find(cur);
      if (!n) break;
      if (n->parent) {
        if (Node* p = Find(n->parent)) p->collapsed = false;
        if (n->status == Status::Done) OpenDone(n->parent);
      }
      cur = n->parent;
    }
  }
}

StrId FilterStr(Filter f) {
  switch (f) {
    case Filter::All: return StrAll;
    case Filter::Open: return StrOpen;
    case Filter::Doing: return StrDoing;
    case Filter::Paused: return StrPaused;
    case Filter::Done: return StrDone;
    case Filter::Changed: return StrChanged;
  }
  return StrOpen;
}

std::wstring FilterLabel() { return Tr(FilterStr(g.filter)); }

void CaptureRect() {
  if (!g.hwnd || IsIconic(g.hwnd)) return;
  RECT r{};
  if (!GetWindowRect(g.hwnd, &r)) return;
  int w = r.right - r.left;
  int h = r.bottom - r.top;
  if (w < 200 || h < 200) return;
  g.winX = r.left;
  g.winY = r.top;
  g.winW = w;
  g.winH = h;
  g.hasRect = true;
}

bool Save();

void InitPaths() {
  wchar_t buf[MAX_PATH]{};
  if (FAILED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, buf))) {
    GetEnvironmentVariableW(L"APPDATA", buf, MAX_PATH);
  }
  g.dir = std::wstring(buf) + L"\\workpin";
  g.file = g.dir + L"\\board.txt";
  g.tmp = g.dir + L"\\board.txt.tmp";
  g.bak = g.dir + L"\\board.txt.bak";
  CreateDirectoryW(g.dir.c_str(), nullptr);
}

bool Save() {
  if (g.hwnd) CaptureRect();
  CreateDirectoryW(g.dir.c_str(), nullptr);
  std::wstring t;
  t.reserve(1024 + g.nodes.size() * 128);
  t += L"# workpin 1\r\n";
  t += L"# 第一个 --- 之前是窗口设置。之后每条记录一块，块之间用 --- 分隔。\r\n";
  t += L"# kind：theme、project、work。status：doing、paused、done。\r\n";
  t += L"# parent 为空表示没有父节点。sort 是同一 parent 内的顺序。\r\n";
  t += L"# collapsed、topmost、locked、startup：0 关，1 开。lang：zh 或 en。\r\n";
  t += L"# updated、viewed 为 Unix 时间毫秒。window 为 x,y,w,h。\r\n";
  t += L"# title、body、folder 写在一行里：换行写成 \\n，反斜杠写成 \\\\。\r\n";
  t += L"# folder 是可打开的文件夹路径，可以为空。\r\n";
  t += L"# Settings end at the first ---. Each later block is one record.\r\n";
  wchar_t b[128];
  swprintf_s(b, L"lang=%s\r\n", g.lang == Lang::En ? L"en" : L"zh");
  t += b;
  swprintf_s(b, L"topmost=%d\r\n", g.topmost ? 1 : 0);
  t += b;
  swprintf_s(b, L"locked=%d\r\n", g.locked ? 1 : 0);
  t += b;
  swprintf_s(b, L"startup=%d\r\n", g.startup ? 1 : 0);
  t += b;
  swprintf_s(b, L"window=%d,%d,%d,%d\r\n", g.winX, g.winY, g.winW, g.winH);
  t += b;
  auto kindName = [](Kind k) {
    if (k == Kind::Project) return L"project";
    if (k == Kind::Work) return L"work";
    return L"theme";
  };
  auto statusName = [](Status s) {
    if (s == Status::Paused) return L"paused";
    if (s == Status::Done) return L"done";
    return L"doing";
  };
  for (const auto& n : g.nodes) {
    t += L"---\r\n";
    swprintf_s(b, L"id=%u\r\n", n.id);
    t += b;
    if (n.parent) swprintf_s(b, L"parent=%u\r\n", n.parent);
    else swprintf_s(b, L"parent=\r\n");
    t += b;
    swprintf_s(b, L"sort=%d\r\n", n.sort);
    t += b;
    swprintf_s(b, L"kind=%s\r\n", kindName(n.kind));
    t += b;
    t += L"title=" + Escape(n.title) + L"\r\n";
    swprintf_s(b, L"status=%s\r\n", statusName(n.status));
    t += b;
    swprintf_s(b, L"collapsed=%d\r\n", n.collapsed ? 1 : 0);
    t += b;
    swprintf_s(b, L"updated=%llu\r\n", static_cast<unsigned long long>(n.updated));
    t += b;
    swprintf_s(b, L"viewed=%llu\r\n", static_cast<unsigned long long>(n.viewed));
    t += b;
    t += L"body=" + Escape(n.body) + L"\r\n";
    t += L"folder=" + Escape(n.folder) + L"\r\n";
  }
  std::string bytes = "\xEF\xBB\xBF";
  bytes += WideToUtf8(t);
  if (!WriteBytes(g.tmp, bytes)) return false;
  if (GetFileAttributesW(g.file.c_str()) != INVALID_FILE_ATTRIBUTES) {
    CopyFileW(g.file.c_str(), g.bak.c_str(), FALSE);
  }
  if (!MoveFileExW(g.tmp.c_str(), g.file.c_str(),
                   MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
    return WriteBytes(g.file, bytes);
  }
  return true;
}

void Load() {
  HANDLE h = CreateFileW(g.file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                         OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (h == INVALID_HANDLE_VALUE) return;
  LARGE_INTEGER sz{};
  if (!GetFileSizeEx(h, &sz) || sz.QuadPart <= 0 || sz.QuadPart > 8 * 1024 * 1024) {
    CloseHandle(h);
    return;
  }
  std::string bytes(static_cast<size_t>(sz.QuadPart), '\0');
  DWORD rd = 0;
  BOOL ok = ReadFile(h, bytes.data(), static_cast<DWORD>(bytes.size()), &rd, nullptr);
  CloseHandle(h);
  if (!ok) return;
  bytes.resize(rd);
  std::wstring text = Utf8ToWide(bytes);
  std::vector<std::wstring> lines;
  std::wstring cur;
  for (wchar_t c : text) {
    if (c == L'\n') {
      if (!cur.empty() && cur.back() == L'\r') cur.pop_back();
      lines.push_back(cur);
      cur.clear();
    } else {
      cur.push_back(c);
    }
  }
  if (!cur.empty()) {
    if (cur.back() == L'\r') cur.pop_back();
    lines.push_back(cur);
  }

  bool settings = true;
  Node rec{};
  bool has = false;
  auto commit = [&]() {
    if (!has) return;
    if (rec.kind != Kind::Theme && rec.kind != Kind::Project && rec.kind != Kind::Work) {
      has = false;
      return;
    }
    if (rec.id == 0 || Find(rec.id)) rec.id = ++g.maxId;
    if (rec.id > g.maxId) g.maxId = rec.id;
    g.nodes.push_back(rec);
    has = false;
  };
  for (const auto& line : lines) {
    std::wstring trimmed = Trim(line);
    if (trimmed.empty()) continue;
    if (trimmed[0] == L'#') continue;
    if (trimmed == L"---") {
      if (settings) {
        settings = false;
        continue;
      }
      commit();
      rec = Node{};
      has = false;
      continue;
    }
    size_t eq = line.find(L'=');
    if (eq == std::wstring::npos) continue;
    std::wstring key = Trim(line.substr(0, eq));
    std::wstring val = line.substr(eq + 1);
    if (settings) {
      std::wstring v = Trim(val);
      if (key == L"lang") g.lang = (v == L"en") ? Lang::En : Lang::Zh;
      else if (key == L"topmost") g.topmost = (v == L"1");
      else if (key == L"locked") g.locked = (v == L"1");
      else if (key == L"startup") {
        g.startup = (v == L"1");
        g.startupInFile = true;
      } else if (key == L"window") {
        int x = 0, y = 0, w = 0, hgt = 0;
        if (swscanf_s(v.c_str(), L"%d,%d,%d,%d", &x, &y, &w, &hgt) == 4 && w >= 320 && hgt >= 480) {
          g.winX = x;
          g.winY = y;
          g.winW = w;
          g.winH = hgt;
          g.hasRect = true;
        }
      }
    } else {
      has = true;
      std::wstring v = Trim(val);
      if (key == L"id") rec.id = static_cast<uint32_t>(wcstoul(v.c_str(), nullptr, 10));
      else if (key == L"parent") {
        rec.parent = v.empty() ? 0 : static_cast<uint32_t>(wcstoul(v.c_str(), nullptr, 10));
      } else if (key == L"sort") rec.sort = static_cast<int32_t>(wcstol(v.c_str(), nullptr, 10));
      else if (key == L"kind") {
        if (v == L"project") rec.kind = Kind::Project;
        else if (v == L"work") rec.kind = Kind::Work;
        else if (v == L"theme") rec.kind = Kind::Theme;
      } else if (key == L"title") rec.title = Unescape(val);
      else if (key == L"status") {
        if (v == L"paused") rec.status = Status::Paused;
        else if (v == L"done") rec.status = Status::Done;
        else rec.status = Status::Doing;
      } else if (key == L"collapsed") rec.collapsed = (v == L"1");
      else if (key == L"updated") rec.updated = _wcstoui64(v.c_str(), nullptr, 10);
      else if (key == L"viewed") rec.viewed = _wcstoui64(v.c_str(), nullptr, 10);
      else if (key == L"body") rec.body = Unescape(val);
      else if (key == L"folder") rec.folder = Unescape(val);
    }
  }
  if (!settings) commit();
}

bool FontFaceIs(HFONT font, const wchar_t* face) {
  HDC dc = GetDC(g.hwnd);
  if (!dc) dc = GetDC(nullptr);
  HFONT old = static_cast<HFONT>(SelectObject(dc, font));
  wchar_t got[80]{};
  GetTextFaceW(dc, 80, got);
  SelectObject(dc, old);
  ReleaseDC(g.hwnd ? g.hwnd : nullptr, dc);
  return _wcsicmp(got, face) == 0;
}

void CreateFontForDpi() {
  if (g.font) {
    DeleteObject(g.font);
    g.font = nullptr;
  }
  const wchar_t* faces[] = {
      L"Noto Sans SC",
      L"Source Han Sans SC",
      L"思源黑体",
      L"DengXian",
      L"Microsoft YaHei UI",
      L"Microsoft YaHei",
  };
  LOGFONTW lf{};
  lf.lfHeight = -MulDiv(13, g.dpi, 96);
  lf.lfWeight = FW_NORMAL;
  lf.lfQuality = CLEARTYPE_NATURAL_QUALITY;
  lf.lfCharSet = DEFAULT_CHARSET;
  for (const wchar_t* face : faces) {
    wcscpy_s(lf.lfFaceName, face);
    HFONT font = CreateFontIndirectW(&lf);
    if (font && FontFaceIs(font, face)) {
      g.font = font;
      break;
    }
    if (font) DeleteObject(font);
  }
  if (!g.font) {
    wcscpy_s(lf.lfFaceName, L"Microsoft YaHei");
    g.font = CreateFontIndirectW(&lf);
  }
  auto apply = [](HWND h) {
    if (h) SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(g.font), TRUE);
  };
  apply(g.search);
  apply(g.titleEd);
  apply(g.folderEd);
  apply(g.bodyEd);
  apply(g.renameEd);
}

void CreateBrushes() {
  g.brBg = CreateSolidBrush(kBg);
  g.brWhite = CreateSolidBrush(kWhite);
  g.brSel = CreateSolidBrush(kSel);
  g.brHover = CreateSolidBrush(kHover);
  g.brLine = CreateSolidBrush(kLine);
  g.brMuted = CreateSolidBrush(kMuted);
  g.brDoing = CreateSolidBrush(kDoing);
  g.brPaused = CreateSolidBrush(kPaused);
  g.brDone = CreateSolidBrush(kDone);
  g.brChange = CreateSolidBrush(kChange);
  g.penLine = CreatePen(PS_SOLID, 1, kLine);
  g.penAccent = CreatePen(PS_SOLID, 2, kDoing);
  g.penNull = static_cast<HPEN>(GetStockObject(NULL_PEN));
  auto iconPen = [](COLORREF c) {
    LOGBRUSH lb{BS_SOLID, c, 0};
    return ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND | PS_JOIN_ROUND, 2, &lb, 0, nullptr);
  };
  g.penMuted = iconPen(kMuted);
  g.penText = iconPen(kText);
  g.penOn = iconPen(kDoing);
  g.penWhite = iconPen(kWhite);
}

LRESULT CALLBACK SubEdit(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR);

void EnsureBackbuf(HDC dc, int w, int h) {
  if (w < 1) w = 1;
  if (h < 1) h = 1;
  if (!g.mem) g.mem = CreateCompatibleDC(dc);
  if (g.bmp && w == g.memW && h == g.memH) return;
  HBITMAP nb = CreateCompatibleBitmap(dc, w, h);
  HBITMAP prev = static_cast<HBITMAP>(SelectObject(g.mem, nb));
  if (!g.bmp) g.stockBmp = prev;
  else DeleteObject(prev);
  g.bmp = nb;
  g.memW = w;
  g.memH = h;
}

void CalcLayout() {
  RECT c{};
  GetClientRect(g.hwnd, &c);
  int W = c.right;
  int H = c.bottom;
  int pad = S(12);
  int btnH = S(28);
  int y1 = S(8);
  HDC dc = GetDC(g.hwnd);
  HFONT old = static_cast<HFONT>(SelectObject(dc, g.font));
  std::wstring fl = FilterLabel();
  int icon = S(28);
  g.lay.lock = R(W - pad - icon, y1, icon, icon);
  g.lay.pin = R(g.lay.lock.left - S(4) - icon, y1, icon, icon);
  g.lay.expandAll = R(g.lay.pin.left - S(4) - icon, y1, icon, icon);
  g.lay.collapseAll = R(g.lay.expandAll.left - S(4) - icon, y1, icon, icon);
  g.lay.addTheme = R(g.lay.collapseAll.left - S(4) - icon, y1, icon, icon);

  int y2 = y1 + btnH + S(8);
  int langW = TextW(dc, Tr(StrLang)) + S(20);
  int filtText = TextW(dc, fl.c_str());
  const Filter filtOpts[] = {Filter::All, Filter::Open, Filter::Doing,
                             Filter::Paused, Filter::Done, Filter::Changed};
  for (Filter f : filtOpts) filtText = Max(filtText, TextW(dc, Tr(FilterStr(f))));
  int filtW = filtText + S(64);
  g.lay.lang = R(pad, y2, langW, btnH);
  g.lay.filter = R(W - pad - filtW, y2, filtW, btnH);
  int sx = g.lay.lang.right + S(8);
  int sw = g.lay.filter.left - S(8) - sx;
  if (sw < S(40)) sw = S(40);
  g.lay.search = R(sx, y2, sw, btnH);
  g.lay.treeTop = y2 + btnH + S(8);

  int detailH = S(236);
  int minTree = S(72);
  if (H - g.lay.treeTop - detailH < minTree) {
    detailH = Max(S(210), H - g.lay.treeTop - minTree);
  }
  g.lay.detailTop = H - detailH;
  g.lay.treeBot = g.lay.detailTop;
  int treeH = Max(1, g.lay.treeBot - g.lay.treeTop);
  int content = static_cast<int>(g.rows.size()) * S(36);
  g.lay.needSb = content > treeH;
  int sb = S(16);
  g.lay.treeRight = W - (g.lay.needSb ? sb : 0);
  g.lay.scroll = R(g.lay.treeRight, g.lay.treeTop, g.lay.needSb ? sb : 0, treeH);

  int x = pad;
  int y = g.lay.detailTop + S(10);
  int innerW = Max(S(40), W - pad * 2);
  g.lay.titleLbl = R(x, y, innerW, S(16));
  y += S(16);
  g.lay.titleEd = R(x, y, innerW, S(26));
  y += S(30);
  g.lay.folderLbl = R(x, y, innerW, S(16));
  y += S(16);
  int folderBtn = S(26);
  g.lay.folderEd = R(x, y, Max(S(40), innerW - folderBtn - S(6)), S(26));
  g.lay.folderBtn = R(g.lay.folderEd.right + S(6), y, folderBtn, S(26));
  y += S(32);
  g.lay.bodyLbl = R(x, y, innerW, S(16));
  y += S(18);
  g.lay.bodyEd = R(x, y, innerW, Max(S(36), H - S(10) - y));

  int ew = TextW(dc, Tr(StrAddTheme)) + S(44);
  int eh = S(32);
  int ex = Max(pad, (W - ew) / 2);
  int ey = g.lay.treeTop + Max(S(48), (treeH - eh) / 2);
  g.lay.emptyBtn = R(ex, ey, ew, eh);

  SelectObject(dc, old);
  ReleaseDC(g.hwnd, dc);
}

void ClampScroll() {
  int content = static_cast<int>(g.rows.size()) * S(36);
  int view = Max(1, g.lay.treeBot - g.lay.treeTop);
  int maxY = Max(0, content - view);
  if (g.scrollY < 0) g.scrollY = 0;
  if (g.scrollY > maxY) g.scrollY = maxY;
}

void SyncScrollBar() {
  if (!g.scroll) return;
  int content = static_cast<int>(g.rows.size()) * S(36);
  int view = Max(1, g.lay.treeBot - g.lay.treeTop);
  SCROLLINFO si{};
  si.cbSize = sizeof(si);
  si.fMask = SIF_PAGE | SIF_POS | SIF_RANGE;
  si.nMin = 0;
  si.nMax = Max(0, content - 1);
  si.nPage = static_cast<UINT>(view);
  si.nPos = g.scrollY;
  SetScrollInfo(g.scroll, SB_CTL, &si, TRUE);
}

Geom GeomOf(HDC dc, int idx);
void PlaceRename();
void LoadDetail();
void CommitDetail();
void FinishRename(bool save);
void InvalidateAll();

void PlaceChildren() {
  if (!g.search) return;
  RECT s = g.lay.search;
  int insetL = S(28);
  int insetR = S(10);
  int insetV = S(5);
  MoveWindow(g.search, s.left + insetL, s.top + insetV,
             Max(1, s.right - s.left - insetL - insetR),
             Max(1, s.bottom - s.top - insetV * 2), TRUE);
  if (g.lay.needSb) {
    ShowWindow(g.scroll, SW_SHOW);
    RECT sb = g.lay.scroll;
    MoveWindow(g.scroll, sb.left, sb.top, Max(1, sb.right - sb.left),
               Max(1, sb.bottom - sb.top), TRUE);
  } else {
    ShowWindow(g.scroll, SW_HIDE);
  }
  bool show = g.sel != 0 && Find(g.sel) != nullptr;
  ShowWindow(g.titleEd, show ? SW_SHOW : SW_HIDE);
  ShowWindow(g.folderEd, show ? SW_SHOW : SW_HIDE);
  ShowWindow(g.bodyEd, show ? SW_SHOW : SW_HIDE);
  if (show) {
    RECT t = g.lay.titleEd;
    RECT f = g.lay.folderEd;
    RECT b = g.lay.bodyEd;
    int px = S(8);
    MoveWindow(g.titleEd, t.left + px, t.top, Max(1, t.right - t.left - px * 2), Max(1, t.bottom - t.top), TRUE);
    MoveWindow(g.folderEd, f.left + px, f.top, Max(1, f.right - f.left - px * 2), Max(1, f.bottom - f.top), TRUE);
    MoveWindow(g.bodyEd, b.left + px, b.top + S(2), Max(1, b.right - b.left - px * 2),
               Max(1, b.bottom - b.top - S(4)), TRUE);
  }
  SyncScrollBar();
  PlaceRename();
}

void Relayout() {
  CalcLayout();
  ClampScroll();
  PlaceChildren();
}

void InvalidateAll() {
  if (g.hwnd) InvalidateRect(g.hwnd, nullptr, FALSE);
}

bool RowVisible(uint32_t id) {
  for (const auto& r : g.rows) {
    if (r.type == RowType::Node && r.id == id) return true;
  }
  return false;
}

void EnsureVisible(uint32_t id) {
  int rowH = S(36);
  int view = Max(1, g.lay.treeBot - g.lay.treeTop);
  for (int i = 0; i < static_cast<int>(g.rows.size()); ++i) {
    if (g.rows[i].type != RowType::Node || g.rows[i].id != id) continue;
    int y = i * rowH;
    if (y < g.scrollY) g.scrollY = y;
    else if (y + rowH > g.scrollY + view) g.scrollY = y + rowH - view;
    ClampScroll();
    return;
  }
}

void ScrollToFirstDoing() {
  int rowH = S(36);
  for (int i = 0; i < static_cast<int>(g.rows.size()); ++i) {
    if (g.rows[i].type != RowType::Node) continue;
    Node* n = Find(g.rows[i].id);
    if (n && n->status == Status::Doing) {
      g.scrollY = i * rowH;
      ClampScroll();
      return;
    }
  }
}

Geom GeomOf(HDC dc, int idx) {
  Geom gm{};
  if (idx < 0 || idx >= static_cast<int>(g.rows.size())) return gm;
  const Row& r = g.rows[idx];
  int rowH = S(36);
  int top = g.lay.treeTop + idx * rowH - g.scrollY;
  int right = g.lay.treeRight;
  gm.row = R(0, top, right, rowH);
  int x = S(8) + r.depth * S(16);
  gm.arrow = R(x, top + (rowH - S(16)) / 2, S(16), S(16));
  if (r.type == RowType::DoneHead) {
    gm.hasArrow = true;
    gm.title = R(x + S(18), top, Max(0, right - S(8) - (x + S(18))), rowH);
    return gm;
  }
  Node* n = Find(r.id);
  if (!n) return gm;
  gm.hasArrow = HasChild(n->id);
  x += S(18);
  int dot = S(10);
  const wchar_t* st = StatusText(n->status);
  int stw = TextW(dc, st);
  gm.status = R(x, top, dot + S(4) + stw, rowH);
  x += dot + S(4) + stw + S(8);

  gm.changed = n->updated > n->viewed;
  int cluster = right - S(8);
  if (gm.changed) {
    int d = S(8);
    gm.dot = R(cluster - d, top + (rowH - d) / 2, d, d);
    cluster -= S(16);
  }
  gm.hasFolder = !n->folder.empty();
  if (gm.hasFolder) {
    int w = S(24);
    int by = top + (rowH - w) / 2;
    gm.folder = R(cluster - w, by, w, w);
    cluster -= w + S(2);
  }
  bool hover = g.hotRow == idx && !g.dragging;
  gm.hasAdd = hover && n->kind != Kind::Work;
  if (hover) {
    auto place = [&](RECT& rc) {
      int w = S(24);
      int by = top + (rowH - w) / 2;
      rc = R(cluster - w, by, w, w);
      cluster -= w + S(2);
    };
    place(gm.del);
    place(gm.ren);
    if (gm.hasAdd) place(gm.add);
  }
  gm.countN = (n->kind == Kind::Work) ? 0 : CachedCount(n->id);
  int countW = 0;
  wchar_t cbuf[16]{};
  if (gm.countN > 0) {
    swprintf_s(cbuf, L"%d", gm.countN);
    countW = TextW(dc, cbuf) + S(8);
  }
  int titleRight = cluster - countW - S(4);
  if (titleRight < x) titleRight = x;
  gm.title = R(x, top, titleRight - x, rowH);
  gm.count = R(titleRight, top, countW, rowH);
  return gm;
}

void PlaceRename() {
  if (!g.renameEd || !g.hwnd) return;
  int idx = -1;
  for (int i = 0; i < static_cast<int>(g.rows.size()); ++i) {
    if (g.rows[i].type == RowType::Node && g.rows[i].id == g.renameId) {
      idx = i;
      break;
    }
  }
  if (idx < 0) {
    ShowWindow(g.renameEd, SW_HIDE);
    return;
  }
  HDC dc = GetDC(g.hwnd);
  HFONT old = static_cast<HFONT>(SelectObject(dc, g.font));
  Geom gm = GeomOf(dc, idx);
  SelectObject(dc, old);
  ReleaseDC(g.hwnd, dc);
  if (gm.title.bottom <= g.lay.treeTop + 1 || gm.title.top >= g.lay.treeBot - 1) {
    ShowWindow(g.renameEd, SW_HIDE);
    return;
  }
  int x = gm.title.left;
  int y = gm.title.top + S(6);
  int w = Max(S(40), gm.title.right - gm.title.left);
  int h = Max(S(16), gm.title.bottom - gm.title.top - S(12));
  ShowWindow(g.renameEd, SW_SHOW);
  MoveWindow(g.renameEd, x, y, w, h, TRUE);
}

int RowIndexAt(POINT pt) {
  if (pt.y < g.lay.treeTop || pt.y >= g.lay.treeBot) return -1;
  int y = pt.y - g.lay.treeTop + g.scrollY;
  if (y < 0) return -1;
  int idx = y / S(36);
  if (idx < 0 || idx >= static_cast<int>(g.rows.size())) return -1;
  return idx;
}

Hit HitTest(POINT pt) {
  Hit h{};
  if (g.lay.folderBtn.bottom > g.lay.folderBtn.top && PtInRect(&g.lay.folderBtn, pt) &&
      g.sel && Find(g.sel)) {
    h.kind = HitKind::FolderBtn;
    return h;
  }
  if (g.lay.addTheme.bottom > g.lay.addTheme.top && PtInRect(&g.lay.addTheme, pt)) {
    h.kind = HitKind::NewTheme;
    return h;
  }
  if (PtInRect(&g.lay.collapseAll, pt)) { h.kind = HitKind::CollapseAll; return h; }
  if (PtInRect(&g.lay.expandAll, pt)) { h.kind = HitKind::ExpandAll; return h; }
  if (PtInRect(&g.lay.pin, pt)) { h.kind = HitKind::PinBtn; return h; }
  if (PtInRect(&g.lay.lock, pt)) { h.kind = HitKind::LockBtn; return h; }
  if (PtInRect(&g.lay.lang, pt)) { h.kind = HitKind::LangBtn; return h; }
  if (PtInRect(&g.lay.filter, pt)) { h.kind = HitKind::FilterBtn; return h; }
  if (g.nodes.empty() && PtInRect(&g.lay.emptyBtn, pt)) { h.kind = HitKind::Empty; return h; }
  int idx = RowIndexAt(pt);
  if (idx < 0) return h;
  h.row = idx;
  h.id = g.rows[idx].id;
  HDC dc = GetDC(g.hwnd);
  HFONT old = static_cast<HFONT>(SelectObject(dc, g.font));
  Geom gm = GeomOf(dc, idx);
  SelectObject(dc, old);
  ReleaseDC(g.hwnd, dc);
  if (g.rows[idx].type == RowType::DoneHead) {
    h.kind = HitKind::Head;
    return h;
  }
  if (gm.hasAdd && PtInRect(&gm.add, pt)) { h.kind = HitKind::Add; return h; }
  if (gm.ren.right > gm.ren.left && PtInRect(&gm.ren, pt)) { h.kind = HitKind::Rename; return h; }
  if (gm.del.right > gm.del.left && PtInRect(&gm.del, pt)) { h.kind = HitKind::Del; return h; }
  if (gm.hasFolder && PtInRect(&gm.folder, pt)) { h.kind = HitKind::Folder; return h; }
  if (gm.hasArrow && PtInRect(&gm.arrow, pt)) { h.kind = HitKind::Arrow; return h; }
  if (PtInRect(&gm.status, pt)) { h.kind = HitKind::Status; return h; }
  if (PtInRect(&gm.title, pt)) { h.kind = HitKind::Title; return h; }
  h.kind = HitKind::Row;
  return h;
}

void LoadDetail() {
  g.suppress = true;
  Node* n = Find(g.sel);
  if (!n) {
    SetWindowTextW(g.titleEd, L"");
    SetWindowTextW(g.folderEd, L"");
    SetWindowTextW(g.bodyEd, L"");
  } else {
    SetWindowTextW(g.titleEd, n->title.c_str());
    SetWindowTextW(g.folderEd, n->folder.c_str());
    std::wstring body = ToCrlf(n->body);
    SetWindowTextW(g.bodyEd, body.c_str());
  }
  g.suppress = false;
  PlaceChildren();
}

void CommitDetail() {
  if (g.suppress || g.committing || !g.sel) return;
  Node* n = Find(g.sel);
  if (!n || !g.titleEd || !g.bodyEd || !g.folderEd) return;
  std::wstring t = GetWinText(g.titleEd);
  std::wstring b = FromCrlf(GetWinText(g.bodyEd));
  std::wstring folder = GetWinText(g.folderEd);
  if (t == n->title && b == n->body && folder == n->folder) return;
  g.committing = true;
  n->title = std::move(t);
  n->body = std::move(b);
  n->folder = std::move(folder);
  n->updated = NowMs();
  Save();
  Rebuild();
  Relayout();
  InvalidateAll();
  g.committing = false;
}

void SelectNode(uint32_t id, bool clear) {
  if (g.inSelect) return;
  g.inSelect = true;
  uint32_t old = g.sel;
  uint64_t oldUp = 0;
  if (Node* n = Find(old)) oldUp = n->updated;
  CommitDetail();
  bool just = false;
  if (Node* n = Find(old)) just = n->updated != oldUp;
  if (g.renameEd) FinishRename(true);
  g.sel = id;
  if (clear && !(just && id == old)) {
    if (Node* n = Find(id); n && n->updated > n->viewed) {
      n->viewed = NowMs();
      Save();
    }
  }
  LoadDetail();
  Rebuild();
  EnsureVisible(id);
  Relayout();
  InvalidateAll();
  if (g.hwnd) SetFocus(g.hwnd);
  g.inSelect = false;
}

void FinishRename(bool save) {
  if (!g.renameEd || g.inRename) return;
  g.inRename = true;
  HWND ed = g.renameEd;
  uint32_t id = g.renameId;
  bool cancel = g.renameCancel || !save;
  std::wstring text;
  if (!cancel) text = GetWinText(ed);
  g.renameEd = nullptr;
  g.renameCancel = false;
  RemoveWindowSubclass(ed, SubEdit, 1);
  DestroyWindow(ed);
  if (!cancel) {
    if (Node* n = Find(id)) {
      if (n->title != text) {
        n->title = std::move(text);
        n->updated = NowMs();
        Save();
      }
    }
  }
  Rebuild();
  if (g.sel == id) LoadDetail();
  Relayout();
  InvalidateAll();
  if (g.hwnd && GetFocus() != g.search) SetFocus(g.hwnd);
  g.inRename = false;
}

void BeginRename(uint32_t id) {
  Node* n = Find(id);
  if (!n) return;
  if (g.renameEd) FinishRename(true);
  g.sel = id;
  LoadDetail();
  Rebuild();
  EnsureVisible(id);
  Relayout();
  g.renameId = id;
  int idx = -1;
  for (int i = 0; i < static_cast<int>(g.rows.size()); ++i) {
    if (g.rows[i].type == RowType::Node && g.rows[i].id == id) idx = i;
  }
  int savedHot = g.hotRow;
  g.hotRow = -1;
  HDC dc = GetDC(g.hwnd);
  HFONT old = static_cast<HFONT>(SelectObject(dc, g.font));
  Geom gm = (idx >= 0) ? GeomOf(dc, idx) : Geom{};
  SelectObject(dc, old);
  ReleaseDC(g.hwnd, dc);
  g.hotRow = savedHot;
  if (idx < 0) return;
  int x = gm.title.left;
  int y = gm.title.top + S(6);
  int w = Max(S(40), gm.title.right - gm.title.left);
  int h = Max(S(16), gm.title.bottom - gm.title.top - S(12));
  g.renameEd = CreateWindowExW(0, L"EDIT", L"",
                               WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | WS_BORDER,
                               x, y, w, h, g.hwnd, reinterpret_cast<HMENU>(103), g.inst, nullptr);
  SendMessageW(g.renameEd, WM_SETFONT, reinterpret_cast<WPARAM>(g.font), TRUE);
  SetWindowTheme(g.renameEd, L"", L"");
  SetWindowSubclass(g.renameEd, SubEdit, 1, 0);
  SetWindowTextW(g.renameEd, n->title.c_str());
  SendMessageW(g.renameEd, EM_SETSEL, 0, -1);
  SetFocus(g.renameEd);
  InvalidateAll();
}

void ApplyDrop() {
  Node* src = Find(g.dragId);
  if (!src || g.dragGap < 0) return;
  uint32_t parent = src->parent;
  bool srcDone = src->status == Status::Done;
  struct Slot { uint32_t id; bool vis; };
  std::vector<Slot> all;
  for (Node* n : ChildrenOf(parent)) {
    if ((n->status == Status::Done) != srcDone) continue;
    all.push_back({n->id, RowVisible(n->id)});
  }
  std::vector<uint32_t> vis;
  for (const auto& s : all) if (s.vis) vis.push_back(s.id);
  auto it = std::find(vis.begin(), vis.end(), g.dragId);
  if (it == vis.end()) return;
  int from = static_cast<int>(it - vis.begin());
  int gap = g.dragGap;
  if (gap > static_cast<int>(vis.size())) gap = static_cast<int>(vis.size());
  if (gap > from) --gap;
  if (gap == from) return;
  uint32_t moved = vis[static_cast<size_t>(from)];
  vis.erase(vis.begin() + from);
  if (gap < 0) gap = 0;
  if (gap > static_cast<int>(vis.size())) gap = static_cast<int>(vis.size());
  vis.insert(vis.begin() + gap, moved);
  int k = 0;
  std::vector<uint32_t> merged;
  merged.reserve(all.size());
  for (const auto& s : all) {
    if (s.vis) merged.push_back(vis[static_cast<size_t>(k++)]);
    else merged.push_back(s.id);
  }
  for (int i = 0; i < static_cast<int>(merged.size()); ++i) {
    if (Node* n = Find(merged[static_cast<size_t>(i)])) n->sort = i;
  }
  Save();
  Rebuild();
  Relayout();
  InvalidateAll();
}

void UpdateDrop(POINT pt) {
  g.dragGap = -1;
  g.dragMarkY = -1;
  Node* src = Find(g.dragId);
  if (!src) return;
  std::vector<int> sibs;
  for (int i = 0; i < static_cast<int>(g.rows.size()); ++i) {
    if (g.rows[i].type != RowType::Node) continue;
    Node* n = Find(g.rows[i].id);
    if (!n || n->parent != src->parent) continue;
    if ((n->status == Status::Done) != (src->status == Status::Done)) continue;
    sibs.push_back(i);
  }
  if (sibs.empty()) return;
  int rowH = S(36);
  int gap = static_cast<int>(sibs.size());
  for (int i = 0; i < static_cast<int>(sibs.size()); ++i) {
    int top = g.lay.treeTop + sibs[i] * rowH - g.scrollY;
    if (pt.y < top + rowH / 2) {
      gap = i;
      break;
    }
  }
  g.dragGap = gap;
  if (gap < static_cast<int>(sibs.size())) {
    g.dragMarkY = g.lay.treeTop + sibs[gap] * rowH - g.scrollY;
  } else {
    int last = sibs.back();
    g.dragMarkY = g.lay.treeTop + last * rowH - g.scrollY + rowH;
  }
}

void CollectIds(uint32_t id, std::vector<uint32_t>& ids, int depth = 0) {
  if (depth > 32) return;
  ids.push_back(id);
  std::vector<uint32_t> kids;
  for (const auto& n : g.nodes) if (n.parent == id) kids.push_back(n.id);
  for (uint32_t k : kids) CollectIds(k, ids, depth + 1);
}

LRESULT CALLBACK ModalProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  ModalState* st = reinterpret_cast<ModalState*>(GetWindowLongPtrW(h, GWLP_USERDATA));
  switch (m) {
    case WM_CREATE: {
      auto* cs = reinterpret_cast<CREATESTRUCTW*>(l);
      st = reinterpret_cast<ModalState*>(cs->lpCreateParams);
      SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));
      st->hwnd = h;
      RECT c{};
      GetClientRect(h, &c);
      int bw = S(96);
      int bh = S(28);
      int by = c.bottom - bh - S(12);
      HWND cancel = CreateWindowExW(0, L"BUTTON", Tr(StrCancel),
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                    c.right - S(16) - bw, by, bw, bh, h,
                                    reinterpret_cast<HMENU>(2), g.inst, nullptr);
      HWND ok = CreateWindowExW(0, L"BUTTON", Tr(StrDelete),
                                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                                c.right - S(16) - bw - S(8) - bw, by, bw, bh, h,
                                reinterpret_cast<HMENU>(1), g.inst, nullptr);
      HWND label = CreateWindowExW(0, L"STATIC", Tr(StrConfirmMsg),
                                   WS_CHILD | WS_VISIBLE | SS_LEFT,
                                   S(16), S(16), c.right - S(32), by - S(24), h,
                                   nullptr, g.inst, nullptr);
      SendMessageW(cancel, WM_SETFONT, reinterpret_cast<WPARAM>(g.font), TRUE);
      SendMessageW(ok, WM_SETFONT, reinterpret_cast<WPARAM>(g.font), TRUE);
      SendMessageW(label, WM_SETFONT, reinterpret_cast<WPARAM>(g.font), TRUE);
      return 0;
    }
    case WM_COMMAND:
      if (!st) break;
      if (LOWORD(w) == 1) st->yes = true;
      if (LOWORD(w) == 1 || LOWORD(w) == 2) {
        st->alive = false;
        DestroyWindow(h);
      }
      return 0;
    case WM_CLOSE:
      if (st) st->alive = false;
      DestroyWindow(h);
      return 0;
    case WM_CTLCOLORSTATIC: {
      SetTextColor(reinterpret_cast<HDC>(w), kText);
      SetBkColor(reinterpret_cast<HDC>(w), kBg);
      return reinterpret_cast<LRESULT>(g.brBg);
    }
    case WM_KEYDOWN:
      if (!st) break;
      if (w == VK_ESCAPE) {
        st->yes = false;
        st->alive = false;
        DestroyWindow(h);
        return 0;
      }
      break;
    default: break;
  }
  return DefWindowProcW(h, m, w, l);
}

bool ConfirmDelete() {
  static bool registered = false;
  if (!registered) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = ModalProc;
    wc.hInstance = g.inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = g.brBg;
    wc.lpszClassName = L"WorkpinModal";
    RegisterClassW(&wc);
    registered = true;
  }
  ModalState st;
  st.alive = true;
  gModal = &st;
  EnableWindow(g.hwnd, FALSE);
  RECT pr{};
  GetWindowRect(g.hwnd, &pr);
  int w = S(420);
  int h = S(168);
  int x = pr.left + ((pr.right - pr.left) - w) / 2;
  int y = pr.top + ((pr.bottom - pr.top) - h) / 2;
  HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME, L"WorkpinModal", Tr(StrDelete),
                             WS_POPUP | WS_CAPTION | WS_SYSMENU,
                             x, y, w, h, g.hwnd, nullptr, g.inst, &st);
  ShowWindow(dlg, SW_SHOW);
  UpdateWindow(dlg);
  MSG msg{};
  while (st.alive && GetMessageW(&msg, nullptr, 0, 0)) {
    if (msg.message == WM_QUIT) {
      st.alive = false;
      PostQuitMessage(static_cast<int>(msg.wParam));
      break;
    }
    if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
      st.yes = false;
      st.alive = false;
      DestroyWindow(dlg);
      continue;
    }
    if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {
      st.yes = true;
      st.alive = false;
      DestroyWindow(dlg);
      continue;
    }
    if (!IsDialogMessageW(dlg, &msg)) {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
  }
  gModal = nullptr;
  EnableWindow(g.hwnd, TRUE);
  SetForegroundWindow(g.hwnd);
  return st.yes;
}

void DeleteId(uint32_t id) {
  if (!Find(id)) return;
  if (HasChild(id)) {
    if (!ConfirmDelete()) return;
  }
  if (g.renameEd) FinishRename(true);
  CommitDetail();
  std::vector<uint32_t> ids;
  CollectIds(id, ids);
  g.undo.clear();
  for (uint32_t k : ids) {
    if (Node* n = Find(k)) g.undo.push_back(*n);
  }
  g.nodes.erase(std::remove_if(g.nodes.begin(), g.nodes.end(), [&](const Node& n) {
    return std::find(ids.begin(), ids.end(), n.id) != ids.end();
  }), g.nodes.end());
  if (std::find(ids.begin(), ids.end(), g.sel) != ids.end()) g.sel = 0;
  if (std::find(ids.begin(), ids.end(), g.renameId) != ids.end()) {
    g.renameId = 0;
  }
  Save();
  LoadDetail();
  Rebuild();
  Relayout();
  InvalidateAll();
  if (g.hwnd) SetFocus(g.hwnd);
}

void UndoDelete() {
  if (g.undo.empty()) return;
  if (g.renameEd) FinishRename(true);
  CommitDetail();
  for (const auto& n : g.undo) {
    if (n.id > g.maxId) g.maxId = n.id;
    if (!Find(n.id)) g.nodes.push_back(n);
  }
  g.undo.clear();
  Save();
  Rebuild();
  Relayout();
  InvalidateAll();
}

void CopyTitle(uint32_t id) {
  Node* n = Find(id);
  if (!n || !OpenClipboard(g.hwnd)) return;
  EmptyClipboard();
  size_t bytes = (n->title.size() + 1) * sizeof(wchar_t);
  HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes);
  if (mem) {
    void* p = GlobalLock(mem);
    if (p) {
      memcpy(p, n->title.c_str(), bytes);
      GlobalUnlock(mem);
      SetClipboardData(CF_UNICODETEXT, mem);
    } else {
      GlobalFree(mem);
    }
  }
  CloseClipboard();
}

void CycleStatus(uint32_t id) {
  Node* n = Find(id);
  if (!n) return;
  if (n->status == Status::Doing) n->status = Status::Paused;
  else if (n->status == Status::Paused) n->status = Status::Done;
  else n->status = Status::Doing;
  n->updated = NowMs();
  Save();
  Rebuild();
  Relayout();
  InvalidateAll();
}

void SetAllCollapsed(bool collapsed) {
  bool changed = false;
  for (auto& n : g.nodes) {
    if (!HasChild(n.id) || n.collapsed == collapsed) continue;
    n.collapsed = collapsed;
    changed = true;
  }
  if (!changed) return;
  Save();
  Rebuild();
  Relayout();
  InvalidateAll();
}

void ToggleCollapse(uint32_t id) {
  Node* n = Find(id);
  if (!n || !HasChild(id)) return;
  n->collapsed = !n->collapsed;
  Save();
  Rebuild();
  Relayout();
  InvalidateAll();
}

void ToggleDone(uint32_t parent) {
  auto it = std::find(g.doneOpen.begin(), g.doneOpen.end(), parent);
  if (it == g.doneOpen.end()) g.doneOpen.push_back(parent);
  else g.doneOpen.erase(it);
  Rebuild();
  Relayout();
  InvalidateAll();
}

void ClearSearchIfNeeded(const Node* n) {
  if (g.queryFold.empty()) return;
  if (Fold(n->title).find(g.queryFold) != std::wstring::npos) return;
  g.query.clear();
  g.queryFold.clear();
  g.suppress = true;
  SetWindowTextW(g.search, L"");
  g.suppress = false;
}

uint32_t AddNode(uint32_t parent, Kind kind) {
  if (g.renameEd) FinishRename(true);
  CommitDetail();
  if (kind == Kind::Project || kind == Kind::Work) {
    if (Node* p = Find(parent)) {
      p->collapsed = false;
      if (p->status == Status::Done && p->parent) OpenDone(p->parent);
    }
  }
  Node n;
  n.id = ++g.maxId;
  n.parent = parent;
  n.kind = kind;
  n.status = Status::Doing;
  n.collapsed = false;
  n.sort = 0;
  for (const auto& e : g.nodes) {
    if (e.parent == parent && e.sort >= n.sort) n.sort = e.sort + 1;
  }
  n.updated = n.viewed = NowMs();
  if (kind == Kind::Project) n.title = Tr(StrNewProject);
  else if (kind == Kind::Work) n.title = Tr(StrNewWork);
  else n.title = Tr(StrNewTheme);
  ClearSearchIfNeeded(&n);
  if (g.filter == Filter::Paused || g.filter == Filter::Done || g.filter == Filter::Changed) {
    g.filter = Filter::All;
  }
  g.nodes.push_back(n);
  g.sel = n.id;
  Save();
  Rebuild();
  EnsureVisible(n.id);
  Relayout();
  BeginRename(n.id);
  return n.id;
}

void ShowFilterMenu() {
  HMENU m = CreatePopupMenu();
  const Filter opts[] = {Filter::All, Filter::Open, Filter::Doing,
                         Filter::Paused, Filter::Done, Filter::Changed};
  const StrId ids[] = {StrAll, StrOpen, StrDoing, StrPaused, StrDone, StrChanged};
  for (int i = 0; i < 6; ++i) {
    UINT f = MF_STRING;
    if (g.filter == opts[i]) f |= MF_CHECKED;
    AppendMenuW(m, f, static_cast<UINT_PTR>(i + 1), Tr(ids[i]));
  }
  POINT p{g.lay.filter.left, g.lay.filter.bottom};
  ClientToScreen(g.hwnd, &p);
  int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN,
                           p.x, p.y, 0, g.hwnd, nullptr);
  DestroyMenu(m);
  if (cmd >= 1 && cmd <= 6) {
    g.filter = opts[cmd - 1];
    g.scrollY = 0;
    Rebuild();
    Relayout();
    InvalidateAll();
  }
}

void ShowContextMenu(uint32_t id, POINT screen) {
  Node* n = Find(id);
  if (!n) return;
  HMENU m = CreatePopupMenu();
  AppendMenuW(m, MF_STRING, 1, Tr(StrRename));
  if (n->kind != Kind::Work) AppendMenuW(m, MF_STRING, 2, Tr(StrAdd));
  AppendMenuW(m, MF_STRING, 3, Tr(StrDelete));
  AppendMenuW(m, MF_STRING, 4, Tr(StrCopy));
  int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, screen.x, screen.y, 0, g.hwnd, nullptr);
  DestroyMenu(m);
  if (cmd == 1) BeginRename(id);
  else if (cmd == 2) {
    Kind k = (n->kind == Kind::Theme) ? Kind::Project : Kind::Work;
    AddNode(id, k);
  } else if (cmd == 3) DeleteId(id);
  else if (cmd == 4) CopyTitle(id);
}

void MoveCursor(int dir) {
  if (g.rows.empty()) return;
  int i = g.cursor;
  if (i < 0) i = (dir > 0) ? -1 : static_cast<int>(g.rows.size());
  i += dir;
  if (i < 0) i = 0;
  if (i >= static_cast<int>(g.rows.size())) i = static_cast<int>(g.rows.size()) - 1;
  g.cursor = i;
  if (g.rows[i].type == RowType::Node) SelectNode(g.rows[i].id, true);
  else {
    EnsureVisible(0);
    int rowH = S(36);
    int y = i * rowH;
    int view = Max(1, g.lay.treeBot - g.lay.treeTop);
    if (y < g.scrollY) g.scrollY = y;
    else if (y + rowH > g.scrollY + view) g.scrollY = y + rowH - view;
    ClampScroll();
    SyncScrollBar();
    InvalidateAll();
  }
}

void OnLeft() {
  if (g.cursor < 0 || g.cursor >= static_cast<int>(g.rows.size())) return;
  const Row& r = g.rows[g.cursor];
  if (r.type == RowType::DoneHead) {
    if (DoneIsOpen(r.id)) ToggleDone(r.id);
    return;
  }
  Node* n = Find(r.id);
  if (!n) return;
  if (HasChild(n->id) && !n->collapsed) {
    ToggleCollapse(n->id);
    return;
  }
  if (n->parent) SelectNode(n->parent, true);
}

void OnRight() {
  if (g.cursor < 0 || g.cursor >= static_cast<int>(g.rows.size())) return;
  const Row& r = g.rows[g.cursor];
  if (r.type == RowType::DoneHead) {
    if (!DoneIsOpen(r.id)) ToggleDone(r.id);
    return;
  }
  Node* n = Find(r.id);
  if (!n) return;
  if (HasChild(n->id) && n->collapsed) {
    ToggleCollapse(n->id);
    return;
  }
  if (g.cursor + 1 < static_cast<int>(g.rows.size()) &&
      g.rows[g.cursor + 1].depth > r.depth) {
    MoveCursor(1);
  }
}

void ToggleTopmost() {
  g.topmost = !g.topmost;
  SetWindowPos(g.hwnd, g.topmost ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
               SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
  Save();
  InvalidateAll();
}

void ToggleLock() {
  g.locked = !g.locked;
  Save();
  InvalidateAll();
}

void ToggleLang() {
  g.lang = (g.lang == Lang::Zh) ? Lang::En : Lang::Zh;
  SendMessageW(g.search, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(Tr(StrSearch)));
  Save();
  Relayout();
  InvalidateAll();
}

void UpdateTip(POINT pt) {
  if (!g.tip || !g.hwnd) return;
  const wchar_t* text = nullptr;
  if (!g.dragging) {
    switch (g.hot.kind) {
      case HitKind::PinBtn: text = Tr(StrPin); break;
      case HitKind::NewTheme: text = Tr(StrAddTheme); break;
      case HitKind::CollapseAll: text = Tr(StrCollapseAll); break;
      case HitKind::ExpandAll: text = Tr(StrExpandAll); break;
      case HitKind::LockBtn: text = Tr(StrLock); break;
      case HitKind::LangBtn: text = Tr(StrLang); break;
      case HitKind::FilterBtn: text = FilterLabel().c_str(); break;
      case HitKind::Add: text = Tr(StrAdd); break;
      case HitKind::Rename: text = Tr(StrRename); break;
      case HitKind::Del: text = Tr(StrDelete); break;
      case HitKind::Folder: text = Tr(StrOpenFolder); break;
      case HitKind::FolderBtn: {
        Node* fn = Find(g.sel);
        text = (fn && fn->folder.empty()) ? Tr(StrChooseFolder) : Tr(StrOpenFolder);
        break;
      }
      default: break;
    }
  }
  TOOLINFOW ti{};
  ti.cbSize = sizeof(ti);
  ti.hwnd = g.hwnd;
  ti.uId = 1;
  if (!text) {
    if (g.tipOn) {
      SendMessageW(g.tip, TTM_TRACKACTIVATE, FALSE, reinterpret_cast<LPARAM>(&ti));
      g.tipOn = false;
    }
    return;
  }
  wchar_t buf[64]{};
  wcscpy_s(buf, text);
  ti.lpszText = buf;
  SendMessageW(g.tip, TTM_UPDATETIPTEXTW, 0, reinterpret_cast<LPARAM>(&ti));
  POINT s = pt;
  ClientToScreen(g.hwnd, &s);
  SendMessageW(g.tip, TTM_TRACKPOSITION, 0, MAKELPARAM(s.x + 14, s.y + 20));
  if (!g.tipOn) {
    SendMessageW(g.tip, TTM_TRACKACTIVATE, TRUE, reinterpret_cast<LPARAM>(&ti));
    g.tipOn = true;
  }
}

void FocusSearch() {
  if (!g.search) return;
  SetFocus(g.search);
  SendMessageW(g.search, EM_SETSEL, 0, -1);
}

bool FocusInEdit() {
  HWND f = GetFocus();
  return f && (f == g.search || f == g.titleEd || f == g.folderEd || f == g.bodyEd || f == g.renameEd);
}

int Ix(RECT rc, int u) { return rc.left + (rc.right - rc.left) * u / 16; }
int Iy(RECT rc, int v) { return rc.top + (rc.bottom - rc.top) * v / 16; }

void Poly(HDC dc, HPEN pen, RECT rc, const int* xy, int npts) {
  POINT p[12]{};
  int n = npts > 12 ? 12 : npts;
  for (int i = 0; i < n; ++i) {
    p[i].x = Ix(rc, xy[i * 2]);
    p[i].y = Iy(rc, xy[i * 2 + 1]);
  }
  HPEN old = static_cast<HPEN>(SelectObject(dc, pen));
  Polyline(dc, p, n);
  SelectObject(dc, old);
}

void Ring(HDC dc, HPEN pen, RECT rc, int cx, int cy, int r) {
  HPEN oldP = static_cast<HPEN>(SelectObject(dc, pen));
  HBRUSH oldB = static_cast<HBRUSH>(SelectObject(dc, GetStockObject(NULL_BRUSH)));
  Ellipse(dc, Ix(rc, cx - r), Iy(rc, cy - r), Ix(rc, cx + r), Iy(rc, cy + r));
  SelectObject(dc, oldB);
  SelectObject(dc, oldP);
}

RECT IconBox(RECT rc) {
  int s = S(16);
  int cx = (rc.left + rc.right) / 2;
  int cy = (rc.top + rc.bottom) / 2;
  return RECT{cx - s / 2, cy - s / 2, cx - s / 2 + s, cy - s / 2 + s};
}

void DrawPlus(HDC dc, RECT rc, HPEN pen) {
  const int h[] = {4, 8, 12, 8};
  const int v[] = {8, 4, 8, 12};
  Poly(dc, pen, rc, h, 2);
  Poly(dc, pen, rc, v, 2);
}

void DrawPencil(HDC dc, RECT rc, HPEN pen) {
  const int xy[] = {12, 3, 14, 5, 6, 13, 3, 13, 3, 10, 12, 3};
  Poly(dc, pen, rc, xy, 6);
}

void DrawFolder(HDC dc, RECT rc, HPEN pen) {
  const int tab[] = {2, 6, 2, 4, 7, 4, 9, 6};
  const int body[] = {2, 6, 14, 6, 14, 13, 2, 13, 2, 6};
  Poly(dc, pen, rc, tab, 4);
  Poly(dc, pen, rc, body, 5);
}

void DrawTrash(HDC dc, RECT rc, HPEN pen) {
  const int lid[] = {3, 5, 13, 5};
  const int handle[] = {6, 5, 6, 3, 10, 3, 10, 5};
  const int body[] = {5, 6, 6, 14, 10, 14, 11, 6};
  Poly(dc, pen, rc, lid, 2);
  Poly(dc, pen, rc, handle, 4);
  Poly(dc, pen, rc, body, 4);
}

void DrawSearch(HDC dc, RECT rc, HPEN pen) {
  Ring(dc, pen, rc, 7, 7, 4);
  const int arm[] = {10, 10, 13, 13};
  Poly(dc, pen, rc, arm, 2);
}

void DrawFunnel(HDC dc, RECT rc, HPEN pen) {
  const int xy[] = {2, 3, 14, 3, 10, 8, 10, 13, 6, 13, 6, 8, 2, 3};
  Poly(dc, pen, rc, xy, 7);
}

void DrawPin(HDC dc, RECT rc, HPEN pen) {
  Ring(dc, pen, rc, 8, 6, 3);
  const int stem[] = {8, 9, 8, 14};
  Poly(dc, pen, rc, stem, 2);
}

void DrawLock(HDC dc, RECT rc, HPEN pen, bool closed) {
  const int body[] = {4, 8, 12, 8, 12, 14, 4, 14, 4, 8};
  Poly(dc, pen, rc, body, 5);
  if (closed) {
    const int sh[] = {5, 8, 5, 5, 7, 3, 9, 3, 11, 5, 11, 8};
    Poly(dc, pen, rc, sh, 6);
  } else {
    const int sh[] = {5, 8, 5, 5, 7, 3, 11, 3, 13, 5, 13, 7};
    Poly(dc, pen, rc, sh, 6);
  }
}

void DrawChevrons(HDC dc, RECT rc, HPEN pen, bool down) {
  if (down) {
    const int a[] = {3, 4, 8, 8, 13, 4};
    const int b[] = {3, 9, 8, 13, 13, 9};
    Poly(dc, pen, rc, a, 3);
    Poly(dc, pen, rc, b, 3);
  } else {
    const int a[] = {3, 7, 8, 3, 13, 7};
    const int b[] = {3, 12, 8, 8, 13, 12};
    Poly(dc, pen, rc, a, 3);
    Poly(dc, pen, rc, b, 3);
  }
}

void DrawChevron(HDC dc, RECT rc, bool expanded) {
  if (expanded) {
    const int xy[] = {4, 6, 8, 10, 12, 6};
    Poly(dc, g.penMuted, rc, xy, 3);
  } else {
    const int xy[] = {6, 4, 10, 8, 6, 12};
    Poly(dc, g.penMuted, rc, xy, 3);
  }
}

void Dot(HDC dc, RECT rc, HBRUSH br) {
  HPEN oldP = static_cast<HPEN>(SelectObject(dc, g.penNull));
  HBRUSH oldB = static_cast<HBRUSH>(SelectObject(dc, br));
  Ellipse(dc, rc.left, rc.top, rc.right, rc.bottom);
  SelectObject(dc, oldB);
  SelectObject(dc, oldP);
}

void RoundFill(HDC dc, RECT rc, HBRUSH fill, HPEN pen, int rad) {
  HPEN oldP = static_cast<HPEN>(SelectObject(dc, pen));
  HBRUSH oldB = static_cast<HBRUSH>(SelectObject(dc, fill));
  RoundRect(dc, rc.left, rc.top, rc.right, rc.bottom, rad, rad);
  SelectObject(dc, oldB);
  SelectObject(dc, oldP);
}

void TextIn(HDC dc, RECT rc, const wchar_t* s, COLORREF c, UINT fmt) {
  SetTextColor(dc, c);
  SetBkMode(dc, TRANSPARENT);
  DrawTextW(dc, s, -1, &rc, fmt | DT_NOPREFIX | DT_SINGLELINE | DT_VCENTER);
}

void PaintRow(HDC dc, int idx) {
  Geom gm = GeomOf(dc, idx);
  if (gm.row.bottom < g.lay.treeTop || gm.row.top > g.lay.treeBot) return;
  const Row& r = g.rows[idx];
  bool hot = idx == g.hotRow;
  bool selected = (r.type == RowType::Node && r.id == g.sel) ||
                  (r.type == RowType::DoneHead && idx == g.cursor);
  if (selected) FillRect(dc, &gm.row, g.brSel);
  else if (hot) FillRect(dc, &gm.row, g.brHover);

  if (r.type == RowType::DoneHead) {
    DrawChevron(dc, gm.arrow, DoneIsOpen(r.id));
    wchar_t buf[64];
    swprintf_s(buf, Tr(StrDoneSection), r.doneCount);
    TextIn(dc, gm.title, buf, kMuted, DT_LEFT | DT_END_ELLIPSIS);
    return;
  }
  Node* n = Find(r.id);
  if (!n) return;
  if (gm.hasArrow) DrawChevron(dc, gm.arrow, !n->collapsed);
  RECT dot = gm.status;
  int d = S(10);
  int dy = gm.row.top + (S(36) - d) / 2;
  RECT dr{dot.left, dy, dot.left + d, dy + d};
  Dot(dc, dr, StatusBrush(n->status));
  RECT st = gm.status;
  st.left += d + S(4);
  TextIn(dc, st, StatusText(n->status), StatusColor(n->status), DT_LEFT | DT_END_ELLIPSIS);
  const wchar_t* title = n->title.empty() ? Tr(StrUntitled) : n->title.c_str();
  TextIn(dc, gm.title, title, n->title.empty() ? kMuted : kText, DT_LEFT | DT_END_ELLIPSIS);
  if (gm.countN > 0) {
    wchar_t cbuf[16];
    swprintf_s(cbuf, L"%d", gm.countN);
    TextIn(dc, gm.count, cbuf, kMuted, DT_LEFT);
  }
  auto ibtn = [&](RECT rc, HitKind kind, int which) {
    if (rc.right <= rc.left) return;
    bool on = hot && g.hot.kind == kind;
    if (on) RoundFill(dc, rc, g.brWhite, g.penNull, S(6));
    HPEN pen = on ? g.penText : g.penMuted;
    RECT box = IconBox(rc);
    if (which == 0) DrawPlus(dc, box, pen);
    else if (which == 1) DrawPencil(dc, box, pen);
    else DrawTrash(dc, box, pen);
  };
  if (gm.hasFolder) {
    bool on = hot && g.hot.kind == HitKind::Folder;
    if (on) RoundFill(dc, gm.folder, g.brWhite, g.penNull, S(6));
    DrawFolder(dc, IconBox(gm.folder), on ? g.penOn : g.penMuted);
  }
  if (gm.hasAdd) ibtn(gm.add, HitKind::Add, 0);
  if (gm.ren.right > gm.ren.left) ibtn(gm.ren, HitKind::Rename, 1);
  if (gm.del.right > gm.del.left) ibtn(gm.del, HitKind::Del, 2);
  if (gm.changed) Dot(dc, gm.dot, g.brChange);
}

void PaintAll(HDC dc, const RECT& client) {
  FillRect(dc, &client, g.brBg);
  SetBkMode(dc, TRANSPARENT);
  RECT mark{S(14), g.lay.pin.top + S(10), S(22), g.lay.pin.top + S(18)};
  Dot(dc, mark, g.brDoing);
  RECT appRc = R(S(28), g.lay.addTheme.top, Max(S(40), g.lay.addTheme.left - S(36)), S(28));
  TextIn(dc, appRc, Tr(StrApp), kText, DT_LEFT);
  auto iconBtn = [&](RECT rc, bool on, bool hot) {
    if (on) RoundFill(dc, rc, g.brSel, g.penNull, S(8));
    else if (hot) RoundFill(dc, rc, g.brHover, g.penNull, S(8));
  };
  iconBtn(g.lay.addTheme, false, g.hot.kind == HitKind::NewTheme);
  iconBtn(g.lay.collapseAll, false, g.hot.kind == HitKind::CollapseAll);
  iconBtn(g.lay.expandAll, false, g.hot.kind == HitKind::ExpandAll);
  iconBtn(g.lay.pin, g.topmost, g.hot.kind == HitKind::PinBtn);
  iconBtn(g.lay.lock, g.locked, g.hot.kind == HitKind::LockBtn);
  DrawPlus(dc, IconBox(g.lay.addTheme), g.penOn);
  DrawChevrons(dc, IconBox(g.lay.collapseAll), g.hot.kind == HitKind::CollapseAll ? g.penText : g.penMuted, false);
  DrawChevrons(dc, IconBox(g.lay.expandAll), g.hot.kind == HitKind::ExpandAll ? g.penText : g.penMuted, true);
  DrawPin(dc, IconBox(g.lay.pin), g.topmost ? g.penOn : g.penMuted);
  DrawLock(dc, IconBox(g.lay.lock), g.locked ? g.penOn : g.penMuted, g.locked);
  if (g.hot.kind == HitKind::LangBtn) RoundFill(dc, g.lay.lang, g.brHover, g.penNull, S(8));
  TextIn(dc, g.lay.lang, Tr(StrLang), kText, DT_CENTER);
  if (g.hot.kind == HitKind::FilterBtn) RoundFill(dc, g.lay.filter, g.brHover, g.penNull, S(8));
  RECT fr = g.lay.filter;
  int fh = fr.bottom - fr.top;
  RECT funnel{fr.left + S(8), fr.top + (fh - S(16)) / 2, fr.left + S(24), fr.top + (fh - S(16)) / 2 + S(16)};
  DrawFunnel(dc, funnel, g.penMuted);
  RECT ftxt = fr;
  ftxt.left += S(30);
  ftxt.right -= S(26);
  TextIn(dc, ftxt, FilterLabel().c_str(), kText, DT_LEFT | DT_NOCLIP);
  RECT fch{fr.right - S(22), fr.top + (fh - S(16)) / 2, fr.right - S(6), fr.top + (fh - S(16)) / 2 + S(16)};
  DrawChevron(dc, fch, true);
  RoundFill(dc, g.lay.search, g.brWhite, g.penNull, S(8));
  RECT mag{g.lay.search.left + S(8), g.lay.search.top + (g.lay.search.bottom - g.lay.search.top - S(16)) / 2,
           g.lay.search.left + S(24), g.lay.search.top + (g.lay.search.bottom - g.lay.search.top - S(16)) / 2 + S(16)};
  DrawSearch(dc, mag, g.penMuted);

  RECT line{0, g.lay.treeTop - 1, client.right, g.lay.treeTop};
  FillRect(dc, &line, g.brLine);
  RECT line2{0, g.lay.detailTop, client.right, g.lay.detailTop + 1};
  FillRect(dc, &line2, g.brLine);

  IntersectClipRect(dc, 0, g.lay.treeTop, g.lay.treeRight, g.lay.treeBot);
  if (g.nodes.empty()) {
    RECT hint = g.lay.emptyBtn;
    hint.top -= S(28);
    hint.bottom = g.lay.emptyBtn.top;
    hint.left = S(12);
    hint.right = client.right - S(12);
    TextIn(dc, hint, Tr(StrEmpty), kMuted, DT_CENTER);
    RoundFill(dc, g.lay.emptyBtn, g.brDoing, g.penNull, S(8));
    RECT plus{g.lay.emptyBtn.left + S(10),
              g.lay.emptyBtn.top + (g.lay.emptyBtn.bottom - g.lay.emptyBtn.top - S(16)) / 2,
              g.lay.emptyBtn.left + S(26),
              g.lay.emptyBtn.top + (g.lay.emptyBtn.bottom - g.lay.emptyBtn.top - S(16)) / 2 + S(16)};
    DrawPlus(dc, plus, g.penWhite);
    RECT et = g.lay.emptyBtn;
    et.left += S(18);
    TextIn(dc, et, Tr(StrAddTheme), kWhite, DT_CENTER);
  } else if (g.rows.empty()) {
    RECT hint{S(12), g.lay.treeTop, client.right - S(12), g.lay.treeBot};
    TextIn(dc, hint, Tr(StrNoMatch), kMuted, DT_CENTER);
  } else {
    for (int i = 0; i < static_cast<int>(g.rows.size()); ++i) PaintRow(dc, i);
    if (g.dragging && g.dragMoved && g.dragMarkY >= g.lay.treeTop && g.dragMarkY <= g.lay.treeBot) {
      HPEN old = static_cast<HPEN>(SelectObject(dc, g.penAccent));
      MoveToEx(dc, S(8), g.dragMarkY, nullptr);
      LineTo(dc, g.lay.treeRight - S(8), g.dragMarkY);
      SelectObject(dc, old);
    }
  }
  SelectClipRgn(dc, nullptr);

  TextIn(dc, g.lay.titleLbl, Tr(StrTitle), kMuted, DT_LEFT);
  TextIn(dc, g.lay.bodyLbl, Tr(StrBody), kMuted, DT_LEFT);
  if (!Find(g.sel)) {
    RECT hint = g.lay.titleEd;
    hint.bottom = g.lay.bodyEd.bottom;
    TextIn(dc, hint, Tr(StrSelect), kMuted, DT_LEFT);
  } else {
    TextIn(dc, g.lay.folderLbl, Tr(StrFolder), kMuted, DT_LEFT);
    RECT tb = g.lay.titleEd;
    InflateRect(&tb, S(4), S(2));
    RoundFill(dc, tb, g.brWhite, g.penNull, S(8));
    RECT fb = g.lay.folderEd;
    InflateRect(&fb, S(4), S(2));
    RoundFill(dc, fb, g.brWhite, g.penNull, S(8));
    bool folderHot = g.hot.kind == HitKind::FolderBtn;
    if (folderHot) RoundFill(dc, g.lay.folderBtn, g.brSel, g.penNull, S(8));
    DrawFolder(dc, IconBox(g.lay.folderBtn), g.penOn);
    RECT bb = g.lay.bodyEd;
    InflateRect(&bb, S(4), S(2));
    RoundFill(dc, bb, g.brWhite, g.penNull, S(8));
  }
}

void OpenPath(const std::wstring& path) {
  if (path.empty()) return;
  DWORD attr = GetFileAttributesW(path.c_str());
  if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY)) {
    ShellExecuteW(g.hwnd, L"explore", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    return;
  }
  if (attr != INVALID_FILE_ATTRIBUTES) {
    std::wstring args = L"/select,\"" + path + L"\"";
    ShellExecuteW(g.hwnd, nullptr, L"explorer.exe", args.c_str(), nullptr, SW_SHOWNORMAL);
    return;
  }
  ShellExecuteW(g.hwnd, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

void PickFolderInto() {
  if (!g.folderEd) return;
  HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  bool uninit = (hr == S_OK);
  BROWSEINFOW bi{};
  bi.hwndOwner = g.hwnd;
  bi.lpszTitle = Tr(StrFolder);
  bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_EDITBOX;
  PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
  if (pidl) {
    wchar_t path[MAX_PATH]{};
    if (SHGetPathFromIDListW(pidl, path)) {
      SetWindowTextW(g.folderEd, path);
      CommitDetail();
    }
    CoTaskMemFree(pidl);
  }
  if (uninit) CoUninitialize();
}

void OnClick(Hit h, POINT pt) {
  switch (h.kind) {
    case HitKind::PinBtn: ToggleTopmost(); return;
    case HitKind::LockBtn: ToggleLock(); return;
    case HitKind::CollapseAll: SetAllCollapsed(true); return;
    case HitKind::ExpandAll: SetAllCollapsed(false); return;
    case HitKind::LangBtn: ToggleLang(); return;
    case HitKind::FilterBtn: ShowFilterMenu(); return;
    case HitKind::Empty:
    case HitKind::NewTheme: AddNode(0, Kind::Theme); return;
    case HitKind::Folder: {
      if (Node* n = Find(h.id)) OpenPath(n->folder);
      return;
    }
    case HitKind::FolderBtn: {
      CommitDetail();
      Node* n = Find(g.sel);
      if (!n) return;
      if (n->folder.empty()) PickFolderInto();
      else OpenPath(n->folder);
      return;
    }
    case HitKind::Head: ToggleDone(h.id); return;
    case HitKind::Arrow: ToggleCollapse(h.id); return;
    case HitKind::Status:
      if (g.sel != h.id) SelectNode(h.id, false);
      else CommitDetail();
      CycleStatus(h.id);
      return;
    case HitKind::Add: {
      Node* n = Find(h.id);
      if (!n || n->kind == Kind::Work) return;
      AddNode(h.id, n->kind == Kind::Theme ? Kind::Project : Kind::Work);
      return;
    }
    case HitKind::Rename: BeginRename(h.id); return;
    case HitKind::Del: DeleteId(h.id); return;
    case HitKind::Title:
    case HitKind::Row:
      SelectNode(h.id, true);
      g.dragging = true;
      g.dragMoved = false;
      g.dragId = h.id;
      g.dragPt = pt;
      g.dragGap = -1;
      SetCapture(g.hwnd);
      return;
    default: break;
  }
}

LRESULT CALLBACK SubEdit(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR) {
  if (m == WM_GETDLGCODE && l && (h == g.renameEd || h == g.titleEd || h == g.folderEd)) {
    const MSG* km = reinterpret_cast<const MSG*>(l);
    if (km->message == WM_KEYDOWN && (km->wParam == VK_RETURN || km->wParam == VK_ESCAPE)) {
      return DefSubclassProc(h, m, w, l) | DLGC_WANTMESSAGE;
    }
  }
  if (m == WM_KEYDOWN && w == 'A' && (GetKeyState(VK_CONTROL) & 0x8000)) {
    SendMessageW(h, EM_SETSEL, 0, -1);
    return 0;
  }
  if (h == g.renameEd) {
    if (m == WM_KEYDOWN && w == VK_RETURN) {
      FinishRename(true);
      return 0;
    }
    if (m == WM_KEYDOWN && w == VK_ESCAPE) {
      g.renameCancel = true;
      FinishRename(false);
      return 0;
    }
  } else if (h == g.titleEd || h == g.search) {
    if (m == WM_KEYDOWN && w == VK_RETURN) {
      SetFocus(g.hwnd);
      return 0;
    }
  }
  return DefSubclassProc(h, m, w, l);
}

HICON MakeTrayIcon() {
  constexpr int n = 32;
  BITMAPV5HEADER bi{};
  bi.bV5Size = sizeof(bi);
  bi.bV5Width = n;
  bi.bV5Height = -n;
  bi.bV5Planes = 1;
  bi.bV5BitCount = 32;
  bi.bV5Compression = BI_BITFIELDS;
  bi.bV5RedMask = 0x00FF0000;
  bi.bV5GreenMask = 0x0000FF00;
  bi.bV5BlueMask = 0x000000FF;
  bi.bV5AlphaMask = 0xFF000000;
  HDC dc = GetDC(nullptr);
  void* bits = nullptr;
  HBITMAP color = CreateDIBSection(dc, reinterpret_cast<BITMAPINFO*>(&bi), DIB_RGB_COLORS, &bits, nullptr, 0);
  ReleaseDC(nullptr, dc);
  if (!color || !bits) {
    if (color) DeleteObject(color);
    return LoadIconW(nullptr, IDI_APPLICATION);
  }
  auto* px = static_cast<uint32_t*>(bits);
  for (int y = 0; y < n; ++y) {
    for (int x = 0; x < n; ++x) {
      int dx = x - 15;
      int dy = y - 15;
      int d2 = dx * dx + dy * dy;
      if (d2 <= 169) px[y * n + x] = 0xFF2F6FEDu;
      else if (d2 <= 196) px[y * n + x] = 0x882F6FEDu;
      else px[y * n + x] = 0;
    }
  }
  uint8_t maskBits[32 * 4]{};
  HBITMAP mask = CreateBitmap(n, n, 1, 1, maskBits);
  ICONINFO ii{};
  ii.fIcon = TRUE;
  ii.hbmColor = color;
  ii.hbmMask = mask;
  HICON icon = CreateIconIndirect(&ii);
  DeleteObject(color);
  DeleteObject(mask);
  return icon ? icon : LoadIconW(nullptr, IDI_APPLICATION);
}

void ApplyStartup() {
  HKEY key = nullptr;
  if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                    0, KEY_SET_VALUE, &key) != ERROR_SUCCESS) {
    return;
  }
  if (g.startup) {
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring cmd = L"\"";
    cmd += path;
    cmd += L"\"";
    RegSetValueExW(key, L"workpin", 0, REG_SZ, reinterpret_cast<const BYTE*>(cmd.c_str()),
                   static_cast<DWORD>((cmd.size() + 1) * sizeof(wchar_t)));
  } else {
    RegDeleteValueW(key, L"workpin");
  }
  RegCloseKey(key);
}

bool PromoteTrayIcon() {
  wchar_t path[MAX_PATH]{};
  if (!GetModuleFileNameW(nullptr, path, MAX_PATH)) return false;
  HKEY root = nullptr;
  if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Control Panel\\NotifyIconSettings", 0,
                    KEY_ENUMERATE_SUB_KEYS | KEY_QUERY_VALUE, &root) != ERROR_SUCCESS) {
    return false;
  }
  bool changed = false;
  wchar_t name[64];
  for (DWORD i = 0;; ++i) {
    DWORD nlen = 64;
    LONG er = RegEnumKeyExW(root, i, name, &nlen, nullptr, nullptr, nullptr, nullptr);
    if (er != ERROR_SUCCESS) break;
    HKEY sub = nullptr;
    if (RegOpenKeyExW(root, name, 0, KEY_QUERY_VALUE | KEY_SET_VALUE, &sub) != ERROR_SUCCESS) continue;
    wchar_t exe[MAX_PATH]{};
    DWORD cb = sizeof(exe);
    DWORD typ = 0;
    bool match = RegQueryValueExW(sub, L"ExecutablePath", nullptr, &typ,
                                  reinterpret_cast<BYTE*>(exe), &cb) == ERROR_SUCCESS &&
                 typ == REG_SZ && _wcsicmp(exe, path) == 0;
    if (match) {
      DWORD uid = 0;
      cb = sizeof(uid);
      if (RegQueryValueExW(sub, L"UID", nullptr, &typ, reinterpret_cast<BYTE*>(&uid), &cb) == ERROR_SUCCESS &&
          uid != kTrayId) {
        match = false;
      }
    }
    if (match) {
      DWORD promoted = 0;
      cb = sizeof(promoted);
      bool already = RegQueryValueExW(sub, L"IsPromoted", nullptr, &typ,
                                      reinterpret_cast<BYTE*>(&promoted), &cb) == ERROR_SUCCESS &&
                     promoted == 1;
      if (!already) {
        DWORD one = 1;
        if (RegSetValueExW(sub, L"IsPromoted", 0, REG_DWORD,
                           reinterpret_cast<const BYTE*>(&one), sizeof(one)) == ERROR_SUCCESS) {
          changed = true;
        }
      }
    }
    RegCloseKey(sub);
  }
  RegCloseKey(root);
  return changed;
}

void AddTrayIcon(HWND hwnd) {
  if (!g.trayIcon) g.trayIcon = MakeTrayIcon();
  NOTIFYICONDATAW nid{};
  nid.cbSize = sizeof(nid);
  nid.hWnd = hwnd;
  nid.uID = kTrayId;
  nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
  nid.uCallbackMessage = WM_TRAY;
  nid.hIcon = g.trayIcon;
  wcscpy_s(nid.szTip, L"workpin");
  g.trayOn = Shell_NotifyIconW(NIM_ADD, &nid) != FALSE;
  if (g.trayOn && PromoteTrayIcon()) {
    Shell_NotifyIconW(NIM_DELETE, &nid);
    g.trayOn = Shell_NotifyIconW(NIM_ADD, &nid) != FALSE;
  }
}

void RemoveTrayIcon(HWND hwnd) {
  if (!g.trayOn) return;
  NOTIFYICONDATAW nid{};
  nid.cbSize = sizeof(nid);
  nid.hWnd = hwnd;
  nid.uID = kTrayId;
  Shell_NotifyIconW(NIM_DELETE, &nid);
  g.trayOn = false;
}

void ShowMain() {
  if (!g.hwnd) return;
  if (IsIconic(g.hwnd)) ShowWindow(g.hwnd, SW_RESTORE);
  ShowWindow(g.hwnd, SW_SHOW);
  SetForegroundWindow(g.hwnd);
}

void ToggleStartup() {
  g.startup = !g.startup;
  ApplyStartup();
  Save();
}

void ShowTrayMenu() {
  HMENU m = CreatePopupMenu();
  AppendMenuW(m, MF_STRING, 1, Tr(StrShow));
  AppendMenuW(m, MF_STRING | (g.startup ? MF_CHECKED : 0), 2, Tr(StrStartup));
  AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(m, MF_STRING, 3, Tr(StrExit));
  POINT p{};
  GetCursorPos(&p);
  SetForegroundWindow(g.hwnd);
  int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY,
                           p.x, p.y, 0, g.hwnd, nullptr);
  DestroyMenu(m);
  PostMessageW(g.hwnd, WM_NULL, 0, 0);
  if (cmd == 1) ShowMain();
  else if (cmd == 2) ToggleStartup();
  else if (cmd == 3) {
    g.quit = true;
    PostMessageW(g.hwnd, WM_CLOSE, 1, 0);
  }
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  switch (msg) {
    case WM_CREATE: {
      g.hwnd = hwnd;
      g.dpi = static_cast<int>(GetDpiForWindow(hwnd));
      if (g.dpi < 96) g.dpi = 96;
      CreateFontForDpi();
      CreateBrushes();
      INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES};
      InitCommonControlsEx(&icc);
      g.search = CreateWindowExW(0, L"EDIT", L"",
                                 WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | WS_TABSTOP,
                                 0, 0, 10, 10, hwnd, reinterpret_cast<HMENU>(100), g.inst, nullptr);
      g.titleEd = CreateWindowExW(0, L"EDIT", L"",
                                  WS_CHILD | ES_AUTOHSCROLL | WS_TABSTOP,
                                  0, 0, 10, 10, hwnd, reinterpret_cast<HMENU>(101), g.inst, nullptr);
      g.folderEd = CreateWindowExW(0, L"EDIT", L"",
                                   WS_CHILD | ES_AUTOHSCROLL | WS_TABSTOP,
                                   0, 0, 10, 10, hwnd, reinterpret_cast<HMENU>(105), g.inst, nullptr);
      g.bodyEd = CreateWindowExW(0, L"EDIT", L"",
                                 WS_CHILD | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL | WS_TABSTOP,
                                 0, 0, 10, 10, hwnd, reinterpret_cast<HMENU>(102), g.inst, nullptr);
      g.scroll = CreateWindowExW(0, L"SCROLLBAR", L"", WS_CHILD | SBS_VERT,
                                 0, 0, 10, 10, hwnd, reinterpret_cast<HMENU>(104), g.inst, nullptr);
      for (HWND h : {g.search, g.titleEd, g.folderEd, g.bodyEd}) {
        SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(g.font), TRUE);
        SetWindowTheme(h, L"", L"");
        SetWindowSubclass(h, SubEdit, 1, 0);
        SendMessageW(h, EM_SETLIMITTEXT, 100000, 0);
      }
      SendMessageW(g.search, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(Tr(StrSearch)));
      g.tip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr,
                              WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP,
                              CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
                              hwnd, nullptr, g.inst, nullptr);
      if (g.tip) {
        TOOLINFOW ti{};
        ti.cbSize = sizeof(ti);
        ti.uFlags = TTF_TRACK | TTF_ABSOLUTE | TTF_TRANSPARENT;
        ti.hwnd = hwnd;
        ti.uId = 1;
        ti.lpszText = const_cast<wchar_t*>(L"");
        SendMessageW(g.tip, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&ti));
        SendMessageW(g.tip, TTM_SETMAXTIPWIDTH, 0, 240);
      }
      if (g.trayIcon) {
        SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(g.trayIcon));
        SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(g.trayIcon));
      }
      AddTrayIcon(hwnd);
      Rebuild();
      Relayout();
      return 0;
    }
    case WM_TRAY:
      if (lParam == WM_LBUTTONUP || lParam == WM_LBUTTONDBLCLK) ShowMain();
      else if (lParam == WM_RBUTTONUP) ShowTrayMenu();
      return 0;
    case WM_DPICHANGED: {
      g.dpi = HIWORD(wParam);
      CreateFontForDpi();
      auto* nr = reinterpret_cast<RECT*>(lParam);
      g.allowGeom = true;
      SetWindowPos(hwnd, nullptr, nr->left, nr->top, nr->right - nr->left, nr->bottom - nr->top,
                   SWP_NOZORDER | SWP_NOACTIVATE);
      g.allowGeom = false;
      Relayout();
      InvalidateAll();
      return 0;
    }
    case WM_SETTINGCHANGE:
      if (!lParam || wcscmp(reinterpret_cast<const wchar_t*>(lParam), L"WindowMetrics") == 0) {
        CreateFontForDpi();
        Relayout();
        InvalidateAll();
      }
      return 0;
    case WM_SIZE:
      Relayout();
      InvalidateAll();
      return 0;
    case WM_GETMINMAXINFO: {
      auto* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
      mmi->ptMinTrackSize.x = S(320);
      mmi->ptMinTrackSize.y = S(480);
      return 0;
    }
    case WM_NCHITTEST: {
      LRESULT hit = DefWindowProcW(hwnd, msg, wParam, lParam);
      if (!g.locked) return hit;
      switch (hit) {
        case HTLEFT: case HTRIGHT: case HTTOP: case HTBOTTOM:
        case HTTOPLEFT: case HTTOPRIGHT: case HTBOTTOMLEFT: case HTBOTTOMRIGHT:
        case HTCAPTION:
          return HTCLIENT;
        default:
          return hit;
      }
    }
    case WM_SYSCOMMAND: {
      WORD cmd = static_cast<WORD>(wParam & 0xFFF0);
      if (g.locked && (cmd == SC_MOVE || cmd == SC_SIZE)) return 0;
      break;
    }
    case WM_WINDOWPOSCHANGING: {
      if (g.ready && g.locked && !g.allowGeom) {
        auto* wp = reinterpret_cast<WINDOWPOS*>(lParam);
        RECT r{};
        GetWindowRect(hwnd, &r);
        if (!(wp->flags & SWP_NOMOVE)) {
          wp->x = r.left;
          wp->y = r.top;
        }
        if (!(wp->flags & SWP_NOSIZE)) {
          wp->cx = r.right - r.left;
          wp->cy = r.bottom - r.top;
        }
      }
      break;
    }
    case WM_ERASEBKGND:
      return 1;
    case WM_PAINT: {
      PAINTSTRUCT ps{};
      HDC dc = BeginPaint(hwnd, &ps);
      RECT c{};
      GetClientRect(hwnd, &c);
      EnsureBackbuf(dc, c.right, c.bottom);
      PaintAll(g.mem, c);
      BitBlt(dc, 0, 0, c.right, c.bottom, g.mem, 0, 0, SRCCOPY);
      EndPaint(hwnd, &ps);
      return 0;
    }
    case WM_CTLCOLOREDIT: {
      SetTextColor(reinterpret_cast<HDC>(wParam), kText);
      SetBkColor(reinterpret_cast<HDC>(wParam), kWhite);
      return reinterpret_cast<LRESULT>(g.brWhite);
    }
    case WM_COMMAND: {
      HWND from = reinterpret_cast<HWND>(lParam);
      if (HIWORD(wParam) == EN_CHANGE && from == g.search && !g.suppress) {
        g.query = GetWinText(g.search);
        g.queryFold = Fold(g.query);
        g.scrollY = 0;
        Rebuild();
        Relayout();
        InvalidateAll();
      } else if (HIWORD(wParam) == EN_KILLFOCUS &&
                 (from == g.titleEd || from == g.folderEd || from == g.bodyEd)) {
        CommitDetail();
      }
      return 0;
    }
    case WM_SETCURSOR: {
      if (LOWORD(lParam) == HTCLIENT) {
        POINT pt{};
        GetCursorPos(&pt);
        ScreenToClient(hwnd, &pt);
        Hit h = HitTest(pt);
        const wchar_t* cur = IDC_ARROW;
        if (h.kind == HitKind::PinBtn || h.kind == HitKind::LockBtn || h.kind == HitKind::LangBtn ||
            h.kind == HitKind::NewTheme || h.kind == HitKind::CollapseAll || h.kind == HitKind::ExpandAll ||
            h.kind == HitKind::FilterBtn || h.kind == HitKind::Empty || h.kind == HitKind::Add ||
            h.kind == HitKind::Rename || h.kind == HitKind::Del || h.kind == HitKind::Status ||
            h.kind == HitKind::Folder || h.kind == HitKind::FolderBtn ||
            h.kind == HitKind::Arrow || h.kind == HitKind::Head) {
          cur = IDC_HAND;
        }
        SetCursor(LoadCursorW(nullptr, cur));
        return TRUE;
      }
      break;
    }
    case WM_MOUSEMOVE: {
      POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
      if (g.dragging) {
        if (!g.dragMoved) {
          if (std::abs(pt.x - g.dragPt.x) + std::abs(pt.y - g.dragPt.y) > 4) g.dragMoved = true;
        }
        if (g.dragMoved) {
          UpdateDrop(pt);
          InvalidateAll();
        }
      } else {
        int idx = RowIndexAt(pt);
        g.hotRow = idx;
        Hit h = HitTest(pt);
        if (h.kind != g.hot.kind || h.row != g.hot.row || h.id != g.hot.id) {
          g.hot = h;
          InvalidateAll();
        } else {
          g.hot = h;
        }
        UpdateTip(pt);
      }
      if (!g.tracking) {
        TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
        TrackMouseEvent(&tme);
        g.tracking = true;
      }
      return 0;
    }
    case WM_MOUSELEAVE:
      g.tracking = false;
      g.hotRow = -1;
      g.hot = {};
      UpdateTip(POINT{0, 0});
      InvalidateAll();
      return 0;
    case WM_LBUTTONDOWN: {
      POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
      g.hotRow = RowIndexAt(pt);
      Hit h = HitTest(pt);
      g.hot = h;
      OnClick(h, pt);
      return 0;
    }
    case WM_PRINTCLIENT: {
      RECT c{};
      GetClientRect(hwnd, &c);
      PaintAll(reinterpret_cast<HDC>(wParam), c);
      return 0;
    }
    case WM_LBUTTONUP:
      if (g.dragging) {
        bool moved = g.dragMoved;
        g.dragging = false;
        if (GetCapture() == hwnd) ReleaseCapture();
        if (moved) ApplyDrop();
        InvalidateAll();
      }
      return 0;
    case WM_LBUTTONDBLCLK: {
      g.dragging = false;
      if (GetCapture() == hwnd) ReleaseCapture();
      POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
      g.hotRow = RowIndexAt(pt);
      Hit h = HitTest(pt);
      if (h.kind == HitKind::Title) BeginRename(h.id);
      return 0;
    }
    case WM_RBUTTONUP: {
      POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
      g.hotRow = RowIndexAt(pt);
      Hit h = HitTest(pt);
      if (h.kind == HitKind::Row || h.kind == HitKind::Title || h.kind == HitKind::Status ||
          h.kind == HitKind::Arrow || h.kind == HitKind::Add || h.kind == HitKind::Rename ||
          h.kind == HitKind::Del) {
        if (g.sel != h.id) SelectNode(h.id, false);
        POINT sp = pt;
        ClientToScreen(hwnd, &sp);
        ShowContextMenu(h.id, sp);
      }
      return 0;
    }
    case WM_MOUSEWHEEL: {
      POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
      ScreenToClient(hwnd, &pt);
      if (pt.y >= g.lay.treeTop && pt.y < g.lay.treeBot) {
        int delta = GET_WHEEL_DELTA_WPARAM(wParam);
        g.scrollY -= (delta / WHEEL_DELTA) * S(36) * 3;
        ClampScroll();
        SyncScrollBar();
        PlaceRename();
        InvalidateAll();
        return 0;
      }
      break;
    }
    case WM_VSCROLL: {
      SCROLLINFO si{};
      si.cbSize = sizeof(si);
      si.fMask = SIF_ALL;
      GetScrollInfo(g.scroll, SB_CTL, &si);
      int pos = si.nPos;
      int line = S(36);
      switch (LOWORD(wParam)) {
        case SB_LINEUP: pos -= line; break;
        case SB_LINEDOWN: pos += line; break;
        case SB_PAGEUP: pos -= static_cast<int>(si.nPage); break;
        case SB_PAGEDOWN: pos += static_cast<int>(si.nPage); break;
        case SB_THUMBTRACK:
        case SB_THUMBPOSITION: pos = si.nTrackPos; break;
        case SB_TOP: pos = 0; break;
        case SB_BOTTOM: pos = si.nMax; break;
        default: break;
      }
      g.scrollY = pos;
      ClampScroll();
      SyncScrollBar();
      PlaceRename();
      InvalidateAll();
      return 0;
    }
    case WM_KEYDOWN:
      if (g.renameEd || FocusInEdit()) break;
      switch (wParam) {
        case VK_UP: MoveCursor(-1); return 0;
        case VK_DOWN: MoveCursor(1); return 0;
        case VK_LEFT: OnLeft(); return 0;
        case VK_RIGHT: OnRight(); return 0;
        case VK_DELETE:
          if (g.cursor >= 0 && g.cursor < static_cast<int>(g.rows.size()) &&
              g.rows[g.cursor].type == RowType::Node) {
            DeleteId(g.rows[g.cursor].id);
          } else if (g.sel) {
            DeleteId(g.sel);
          }
          return 0;
        case VK_F2:
          if (g.sel) BeginRename(g.sel);
          return 0;
        default: break;
      }
      break;
    case WM_EXITSIZEMOVE:
      Save();
      return 0;
    case WM_CLOSE:
      if (wParam == 0 && !g.quit) {
        if (g.renameEd) FinishRename(true);
        CommitDetail();
        Save();
        ShowWindow(hwnd, SW_HIDE);
        return 0;
      }
      if (g.renameEd) FinishRename(true);
      CommitDetail();
      Save();
      DestroyWindow(hwnd);
      return 0;
    case WM_DESTROY:
      RemoveTrayIcon(hwnd);
      if (g.mem) {
        if (g.stockBmp) SelectObject(g.mem, g.stockBmp);
        if (g.bmp) DeleteObject(g.bmp);
        DeleteDC(g.mem);
        g.mem = nullptr;
        g.bmp = nullptr;
      }
      if (g.font) DeleteObject(g.font);
      for (HBRUSH br : {g.brBg, g.brWhite, g.brSel, g.brHover, g.brLine, g.brMuted,
                        g.brDoing, g.brPaused, g.brDone, g.brChange}) {
        if (br) DeleteObject(br);
      }
      if (g.penLine) DeleteObject(g.penLine);
      if (g.penAccent) DeleteObject(g.penAccent);
      if (g.penMuted) DeleteObject(g.penMuted);
      if (g.penText) DeleteObject(g.penText);
      if (g.penOn) DeleteObject(g.penOn);
      if (g.penWhite) DeleteObject(g.penWhite);
      PostQuitMessage(0);
      return 0;
    default: break;
  }
  return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void ClampToVisible(int& x, int& y, int w, int h) {
  int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
  int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
  int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
  int vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
  if (w > vw) w = vw;
  if (h > vh) h = vh;
  if (x + 80 > vx + vw) x = vx + vw - w;
  if (y + 80 > vy + vh) y = vy + vh - h;
  if (x + w < vx + 80) x = vx;
  if (y + h < vy + 80) y = vy;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\workpin");
  if (GetLastError() == ERROR_ALREADY_EXISTS) {
    HWND existing = FindWindowW(L"WorkpinWindow", nullptr);
    if (existing) {
      ShowWindow(existing, SW_SHOW);
      if (IsIconic(existing)) ShowWindow(existing, SW_RESTORE);
      DWORD tid = GetWindowThreadProcessId(existing, nullptr);
      AttachThreadInput(GetCurrentThreadId(), tid, TRUE);
      SetForegroundWindow(existing);
      BringWindowToTop(existing);
      AttachThreadInput(GetCurrentThreadId(), tid, FALSE);
    }
    if (mutex) CloseHandle(mutex);
    return 0;
  }

  g.inst = inst;
  InitPaths();
  Load();
  ApplyStartup();
  if (!g.startupInFile) Save();
  ExpandStartup();
  g.trayIcon = MakeTrayIcon();

  HDC screen = GetDC(nullptr);
  g.dpi = GetDeviceCaps(screen, LOGPIXELSX);
  ReleaseDC(nullptr, screen);
  if (g.dpi < 96) g.dpi = 96;

  WNDCLASSW wc{};
  wc.style = CS_DBLCLKS | CS_HREDRAW | CS_VREDRAW;
  wc.lpfnWndProc = WndProc;
  wc.hInstance = inst;
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hIcon = g.trayIcon ? g.trayIcon : LoadIconW(nullptr, IDI_APPLICATION);
  wc.lpszClassName = L"WorkpinWindow";
  RegisterClassW(&wc);

  int w = g.hasRect ? g.winW : S(420);
  int h = g.hasRect ? g.winH : S(720);
  int x = CW_USEDEFAULT;
  int y = CW_USEDEFAULT;
  if (g.hasRect) {
    x = g.winX;
    y = g.winY;
    ClampToVisible(x, y, w, h);
  } else {
    RECT wa{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    x = wa.left + (wa.right - wa.left - w) / 2;
    y = wa.top + (wa.bottom - wa.top - h) / 2;
  }
  DWORD ex = WS_EX_APPWINDOW;
  if (g.topmost) ex |= WS_EX_TOPMOST;
  HWND hwnd = CreateWindowExW(ex, L"WorkpinWindow", L"workpin",
                              WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
                              x, y, w, h, nullptr, nullptr, inst, nullptr);
  if (!hwnd) return 1;
  ScrollToFirstDoing();
  SyncScrollBar();
  ShowWindow(hwnd, SW_SHOW);
  UpdateWindow(hwnd);
  g.ready = true;

  MSG msg{};
  while (GetMessageW(&msg, nullptr, 0, 0)) {
    if (msg.message == WM_KEYDOWN && (GetKeyState(VK_CONTROL) & 0x8000)) {
      if (msg.wParam == 'N') {
        AddNode(0, Kind::Theme);
        continue;
      }
      if (msg.wParam == 'F') {
        FocusSearch();
        continue;
      }
      if (msg.wParam == 'Z' && !FocusInEdit()) {
        UndoDelete();
        continue;
      }
    }
    if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {
      HWND focus = GetFocus();
      if (focus && focus == g.renameEd) {
        FinishRename(true);
        continue;
      }
      if (focus && (focus == g.titleEd || focus == g.folderEd)) {
        SetFocus(g.hwnd);
        continue;
      }
    }
    if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE && g.renameEd && GetFocus() == g.renameEd) {
      g.renameCancel = true;
      FinishRename(false);
      continue;
    }
    if (msg.message == WM_KEYDOWN && msg.wParam == VK_DELETE && !FocusInEdit()) {
      if (g.cursor >= 0 && g.cursor < static_cast<int>(g.rows.size()) &&
          g.rows[g.cursor].type == RowType::Node) {
        DeleteId(g.rows[g.cursor].id);
      } else if (g.sel) {
        DeleteId(g.sel);
      }
      continue;
    }
    if (g.hwnd && IsDialogMessageW(g.hwnd, &msg)) continue;
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  if (mutex) CloseHandle(mutex);
  return static_cast<int>(msg.wParam);
}
