#define UNICODE
#define _UNICODE
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#define _WIN32_IE 0x0A00

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <uxtheme.h>
#include <winver.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cwchar>
#include <cwctype>
#include <string>
#include <vector>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "uxtheme.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "version.lib")

namespace {

// 绘制基础函数前置声明：工具窗口等早于绘制区定义的代码也要用
void RoundFill(HDC dc, RECT rc, HBRUSH fill, HPEN pen, int rad);
void TextIn(HDC dc, RECT rc, const wchar_t* s, COLORREF c, UINT fmt);
void TextInF(HDC dc, RECT rc, const wchar_t* s, COLORREF c, UINT fmt, HFONT f);
int TextWF(HDC dc, HFONT f, const wchar_t* s);
struct Palette {
  COLORREF bg;
  COLORREF card;
  COLORREF field;
  COLORREF scroll;
  COLORREF text;
  COLORREF muted;
  COLORREF line;
  COLORREF sel;
  COLORREF hover;
  COLORREF accent;
  COLORREF onAccent;
  COLORREF doing;
  COLORREF paused;
  COLORREF done;
  COLORREF change;
};

// 皮肤 = 一套配色 + 形态尺寸。加皮肤：在这里追加一行，名字和 id 自己取，
// id 会写进 board.txt 的 skin=，改 id 会让老配置退回跟随系统。
struct Skin {
  const wchar_t* id;
  const wchar_t* nameZh;
  const wchar_t* nameEn;
  bool dark;
  Palette pal;
  int radius;
  int rowH;
  int ctrlH;
};

// Ink：浅色，近黑文字 + 靛蓝强调（Vercel / shadcn 一类的克制感）
constexpr Palette kPalInk{
    .bg = RGB(0xFA, 0xFA, 0xFA),
    .card = RGB(0xFF, 0xFF, 0xFF),
    .field = RGB(0xF5, 0xF6, 0xF8),
    .scroll = RGB(0xC4, 0xC8, 0xD0),
    .text = RGB(0x0E, 0x11, 0x16),
    .muted = RGB(0x66, 0x70, 0x85),
    .line = RGB(0xE5, 0xE7, 0xEB),
    .sel = RGB(0xEE, 0xF0, 0xFE),
    .hover = RGB(0xF2, 0xF3, 0xF5),
    .accent = RGB(0x4F, 0x46, 0xE5),
    .onAccent = RGB(0xFF, 0xFF, 0xFF),
    .doing = RGB(0x4F, 0x46, 0xE5),
    .paused = RGB(0xB4, 0x53, 0x09),
    .done = RGB(0x15, 0x80, 0x3D),
    .change = RGB(0xDC, 0x26, 0x26),
};

// Graphite：深灰黑 + 淡靛蓝强调（Linear 一类的产品感）
constexpr Palette kPalGraphite{
    .bg = RGB(0x0D, 0x0E, 0x11),
    .card = RGB(0x16, 0x18, 0x1D),
    .field = RGB(0x10, 0x12, 0x16),
    .scroll = RGB(0x3B, 0x40, 0x49),
    .text = RGB(0xE7, 0xE9, 0xEC),
    .muted = RGB(0x8B, 0x93, 0xA1),
    .line = RGB(0x23, 0x26, 0x2D),
    .sel = RGB(0x1C, 0x22, 0x33),
    .hover = RGB(0x19, 0x1C, 0x22),
    .accent = RGB(0x7C, 0x8C, 0xFF),
    .onAccent = RGB(0x0D, 0x0E, 0x11),
    .doing = RGB(0x7C, 0x8C, 0xFF),
    .paused = RGB(0xE3, 0xB3, 0x41),
    .done = RGB(0x46, 0xC8, 0x7B),
    .change = RGB(0xFF, 0x7B, 0x72),
};

// Midnight：深蓝黑 + GitHub 蓝（开发者工具常用的那一套）
constexpr Palette kPalMidnight{
    .bg = RGB(0x0B, 0x0F, 0x14),
    .card = RGB(0x12, 0x18, 0x1F),
    .field = RGB(0x0E, 0x13, 0x19),
    .scroll = RGB(0x39, 0x40, 0x4A),
    .text = RGB(0xE6, 0xED, 0xF3),
    .muted = RGB(0x7D, 0x85, 0x90),
    .line = RGB(0x21, 0x26, 0x2D),
    .sel = RGB(0x12, 0x23, 0x3A),
    .hover = RGB(0x16, 0x1D, 0x26),
    .accent = RGB(0x2F, 0x81, 0xF7),
    .onAccent = RGB(0xFF, 0xFF, 0xFF),
    .doing = RGB(0x2F, 0x81, 0xF7),
    .paused = RGB(0xD2, 0x99, 0x22),
    .done = RGB(0x3F, 0xB9, 0x50),
    .change = RGB(0xF8, 0x51, 0x49),
};

constexpr Skin kSkins[] = {
    {L"ink-light", L"浅色 Ink", L"Ink Light", false, kPalInk, 10, 36, 32},
    {L"graphite", L"深色 Graphite", L"Graphite", true, kPalGraphite, 10, 36, 32},
    {L"midnight", L"深色 Midnight", L"Midnight", true, kPalMidnight, 10, 36, 32},
};
constexpr int kSkinCount = static_cast<int>(sizeof(kSkins) / sizeof(kSkins[0]));

// 可选字体。face 是 GDI 字体名，titleFace 是标题用的字重变体（留空表示同 face）。
// 只列出本机装了的，装上新字体后会自己出现在「更多 → 字体」里。
struct FontChoice {
  const wchar_t* face;
  const wchar_t* titleFace;
  const wchar_t* nameZh;
  const wchar_t* nameEn;
};

constexpr FontChoice kFonts[] = {
    {L"DengXian", L"", L"等线 DengXian", L"DengXian"},
    {L"Microsoft YaHei UI", L"", L"微软雅黑（网页默认）", L"Microsoft YaHei UI"},
    {L"Microsoft YaHei", L"", L"微软雅黑（经典）", L"Microsoft YaHei"},
    {L"Noto Sans SC", L"Noto Sans SC Medium", L"思源黑体 Noto", L"Noto Sans SC"},
    {L"MiSans", L"MiSans Semibold", L"MiSans 小米", L"MiSans"},
    {L"HarmonyOS Sans SC", L"", L"鸿蒙黑体", L"HarmonyOS Sans SC"},
    {L"PingFang SC", L"", L"苹方", L"PingFang SC"},
    {L"Alibaba PuHuiTi 3.0", L"", L"阿里巴巴普惠体", L"Alibaba PuHuiTi 3.0"},
};
constexpr int kFontCount = static_cast<int>(sizeof(kFonts) / sizeof(kFonts[0]));

COLORREF kBg = kPalInk.bg;
COLORREF kCard = kPalInk.card;
COLORREF kField = kPalInk.field;
COLORREF kScroll = kPalInk.scroll;
COLORREF kWhite = kPalInk.card;
COLORREF kText = kPalInk.text;
COLORREF kMuted = kPalInk.muted;
COLORREF kLine = kPalInk.line;
COLORREF kSel = kPalInk.sel;
COLORREF kHover = kPalInk.hover;
COLORREF kAccent = kPalInk.accent;
COLORREF kOnAccent = kPalInk.onAccent;
COLORREF kDoing = kPalInk.doing;
COLORREF kPaused = kPalInk.paused;
COLORREF kDone = kPalInk.done;
COLORREF kChange = kPalInk.change;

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
  StrOpenWith, StrExplorer, StrAddTool, StrEditTool, StrDeleteTool, StrScanTools,
  StrToolName, StrToolExe, StrToolArgs, StrPickFolder, StrPickExe, StrOk,
  StrToolHint, StrAddToolTitle, StrEditToolTitle, StrExeFilter, StrToolNamePh,
  StrPreview, StrSampleFolder,
  StrTheme, StrThemeAuto, StrNew, StrMore, StrFont, StrFontAuto, StrManageTools, StrShortName,
  StrClose, StrScanning, StrScanDone, StrScanCancel, StrScanNone,
  StrScanPick, StrScanPickHint, StrScanPickEmpty, StrPickAll, StrPickNone, StrPickAdd,
  StrToolCount, StrToolHintBar,
  StrToolAdd, StrToolEdit, StrToolDelete, StrMoveUp, StrMoveDown, StrToolColor, StrScan,
  StrNoTools,
  StrColorBlue, StrColorPurple, StrColorGreen, StrColorOrange, StrColorPink, StrColorGray,
  StrCustomColor,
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
    L"打开方式", L"资源管理器", L"添加工具…", L"编辑工具", L"删除工具", L"扫描已安装的 IDE",
    L"名称", L"程序", L"参数", L"选文件夹", L"选程序", L"确定",
    L"选择安装文件夹即可，程序会自动找出 exe 并填好参数，一般不用改。\n"
    L"{path} 换成条目的文件夹；{sln} 换成文件夹里的 .sln，没有就退回文件夹。\n"
    L"Code / DevEco / IDEA 用 \"{path}\"，Visual Studio 用 \"{sln}\"。",
    L"添加工具", L"编辑工具",
    L"程序 (*.exe)|*.exe|所有文件 (*.*)|*.*|", L"未命名工具",
    L"将执行： ", L"D:\\Work\\示例工程",
    L"主题", L"跟随系统", L"新建", L"更多", L"字体", L"自动（等线优先）", L"工具…", L"简写",
    L"× 关闭", L"正在扫描已安装的 IDE…", L"已添加 %d 个工具", L"扫描完成，未添加", L"没有发现新的工具",
    L"扫描结果", L"找到 %d 个工具，勾选要添加的", L"没有发现新的工具，已配置的 IDE 不会重复出现",
    L"全选", L"全不选", L"＋ 添加选中",
    L"共 %d 个工具", L"双击行可编辑，选中后可用下方按钮",
    L"＋ 添加", L"✎ 编辑", L"× 删除", L"↑ 上移", L"↓ 下移", L"● 颜色", L"扫描",
    L"还没有工具，点下面的「添加」或「扫描」",
    L"蓝", L"紫", L"绿", L"橙", L"粉", L"灰", L"自定义色…",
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
    L"Open with", L"File Explorer", L"Add tool...", L"Edit tool", L"Delete tool", L"Scan installed IDEs",
    L"Name", L"Program", L"Arguments", L"Folder...", L"Program...", L"OK",
    L"Pick the install folder and workpin fills in the exe and arguments for you.\n"
    L"{path} is the item's folder; {sln} is a .sln inside it, falling back to the folder.\n"
    L"Use \"{path}\" for Code / DevEco / IDEA, \"{sln}\" for Visual Studio.",
    L"Add tool", L"Edit tool",
    L"Programs (*.exe)|*.exe|All files (*.*)|*.*|", L"Untitled tool",
    L"Runs: ", L"D:\\Work\\sample-project",
    L"Theme", L"Follow system", L"New", L"More", L"Font", L"Auto (preferred)", L"Tools...", L"Short",
    L"× Close", L"Scanning installed IDEs...", L"Added %d tool(s)", L"Scan finished, nothing added",
    L"No new tools found",
    L"Scan results", L"Found %d tool(s). Pick the ones to add.", L"No new tools found. Configured ones are skipped.",
    L"All", L"None", L"+ Add selected",
    L"%d tool(s)", L"Double-click a row to edit; use the buttons below",
    L"＋ Add", L"✎ Edit", L"× Delete", L"↑ Up", L"↓ Down", L"● Color", L"Scan",
    L"No tools yet. Use Add or Scan below.",
    L"Blue", L"Purple", L"Green", L"Orange", L"Pink", L"Gray", L"Custom color...",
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
  std::wstring tool;
  bool show = false;
};

struct Tool {
  std::wstring name;
  std::wstring exe;
  std::wstring args = L"{path}";
  std::wstring shortName;
  COLORREF color = CLR_INVALID;
};

enum class RowType : uint8_t { Node, DoneHead };

struct Row {
  RowType type = RowType::Node;
  uint32_t id = 0;
  int depth = 0;
  int doneCount = 0;
};

enum class HitKind : uint8_t {
  None, Row, Title, Arrow, Status, Add, Rename, Head, ScrollThumb, ScrollTrack,
  BodyThumb, BodyTrack, BodyLock,
  Empty, FilterBtn, NewTheme, MoreBtn, Folder, FolderBtn, ToolBtn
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
  RECT dot{};
  RECT folder{};
  RECT badge{};
  bool hasFolder = false;
  bool hasBadge = false;
  bool hasArrow = false;
  bool hasAdd = false;
  bool changed = false;
  int countN = 0;
};

struct Layout {
  RECT addTheme{};
  RECT more{};
  RECT search{};
  RECT filter{};
  RECT emptyBtn{};
  RECT detailCard{};
  RECT titleLbl{};
  RECT titleEd{};
  RECT folderLbl{};
  RECT folderEd{};
  RECT folderBtn{};
  RECT toolBtn{};
  RECT bodyLbl{};
  RECT bodyLock{};
  RECT bodyEd{};
  RECT bodyScroll{};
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
  HWND tip = nullptr;
  bool tipOn = false;
  HFONT font = nullptr;
  HFONT fontSmall = nullptr;
  HFONT fontTitle = nullptr;
  HFONT fontMono = nullptr;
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
  HBRUSH brAccent = nullptr;
  HBRUSH brField = nullptr;
  HBRUSH brScroll = nullptr;
  HBRUSH brOnAccent = nullptr;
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
  int skin = -1;
  int fontPick = -1;
  bool dark = false;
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
  std::vector<Tool> tools;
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

  bool sbDrag = false;
  int sbGrab = 0;
  bool bodyLocked = true;
  bool bodySbDrag = false;
  int bodySbGrab = 0;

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
int Min(int a, int b) { return a < b ? a : b; }

RECT R(int x, int y, int w, int h) {
  RECT r{x, y, x + w, y + h};
  return r;
}

const wchar_t* Tr(StrId id) { return kStr[static_cast<int>(g.lang)][id]; }

bool SystemUsesDark() {
  HKEY key = nullptr;
  if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                    0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) {
    return false;
  }
  DWORD val = 1;
  DWORD cb = sizeof(val);
  DWORD type = 0;
  bool dark = false;
  if (RegQueryValueExW(key, L"AppsUseLightTheme", nullptr, &type, reinterpret_cast<BYTE*>(&val), &cb) ==
          ERROR_SUCCESS &&
      type == REG_DWORD) {
    dark = (val == 0);
  }
  RegCloseKey(key);
  return dark;
}

const Skin& ActiveSkin();
void SetSkin(int skin);
void SetFontPick(int pick);
const wchar_t* SkinName(int i);
void ToggleTopmost();
void ToggleLock();
void ToggleLang();

void ApplyPalette() {
  const Skin& s = ActiveSkin();
  g.dark = s.dark;
  const Palette& p = s.pal;
  kBg = p.bg;
  kCard = p.card;
  kField = p.field;
  kScroll = p.scroll;
  kWhite = p.card;
  kText = p.text;
  kMuted = p.muted;
  kLine = p.line;
  kSel = p.sel;
  kHover = p.hover;
  kAccent = p.accent;
  kOnAccent = p.onAccent;
  kDoing = p.doing;
  kPaused = p.paused;
  kDone = p.done;
  kChange = p.change;
}

const Skin& ActiveSkin() {
  if (g.skin >= 0 && g.skin < kSkinCount) return kSkins[g.skin];
  const bool wantDark = SystemUsesDark();
  for (const Skin& s : kSkins) {
    if (s.dark == wantDark) return s;
  }
  return kSkins[0];
}

int SkinRadius() { return S(ActiveSkin().radius); }
int RowH() { return S(ActiveSkin().rowH); }
int CtrlH() { return S(ActiveSkin().ctrlH); }

void ThemeControl(HWND h) {
  if (!h) return;
  const wchar_t* theme = g.dark ? L"DarkMode_Explorer" : L"";
  SetWindowTheme(h, theme, theme);
}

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

int TextWF(HDC dc, HFONT f, const wchar_t* s) {
  if (!s || !*s || !f) return 0;
  HFONT old = static_cast<HFONT>(SelectObject(dc, f));
  int w = TextW(dc, s);
  SelectObject(dc, old);
  return w;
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

const Tool* FindTool(const std::wstring& name) {
  if (name.empty()) return nullptr;
  for (const auto& t : g.tools) {
    if (t.name == name) return &t;
  }
  return nullptr;
}

COLORREF ToolColor(const Tool* t) {
  if (!t) return kMuted;
  if (t->color != CLR_INVALID) return t->color;
  static const COLORREF palette[] = {RGB(0x0E, 0x86, 0xD4), RGB(0x6E, 0x4F, 0xCB),
                                     RGB(0x2B, 0xA7, 0x74), RGB(0xD9, 0x7A, 0x2B),
                                     RGB(0xC0, 0x39, 0x7B)};
  unsigned h = 0;
  for (wchar_t ch : t->name) h = h * 131u + static_cast<unsigned>(ch);
  return palette[h % 5];
}

std::wstring ToolBadge(const Tool* t) {
  if (!t) return L"";
  if (!t->shortName.empty()) return t->shortName;
  const std::wstring& n = t->name;
  if (n.find(L"2022") != std::wstring::npos) return L"VS 2022";
  if (n.find(L"2019") != std::wstring::npos) return L"VS 2019";
  if (n.find(L"DevEco") != std::wstring::npos) return L"DevEco";
  if (n.find(L"Code") != std::wstring::npos) return L"Code";
  if (n.find(L"Visual Studio") != std::wstring::npos) return L"VS";
  std::wstring s = n;
  if (s.size() > 6) s = s.substr(0, 6) + L"…";
  return s;
}

int FindToolIndex(const std::wstring& name) {
  if (name.empty()) return -1;
  for (int i = 0; i < static_cast<int>(g.tools.size()); ++i) {
    if (g.tools[i].name == name) return i;
  }
  return -1;
}

void OpenNodeFolder(const Node* n);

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
  t += L"# tool 写在设置区，格式为 name|exe|args，args 里的 {path} 会替换成条目的 folder。\r\n";
  t += L"# 记录块里的 tool 填工具名，留空表示用资源管理器打开。\r\n";
  t += L"# Settings end at the first ---. Each later block is one record.\r\n";
  wchar_t b[128];
  swprintf_s(b, L"lang=%s\r\n", g.lang == Lang::En ? L"en" : L"zh");
  t += b;
  swprintf_s(b, L"skin=%s\r\n", (g.skin >= 0 && g.skin < kSkinCount) ? kSkins[g.skin].id : L"auto");
  t += b;
  swprintf_s(b, L"font=%s\r\n",
             (g.fontPick >= 0 && g.fontPick < kFontCount) ? kFonts[g.fontPick].face : L"auto");
  t += b;
  swprintf_s(b, L"topmost=%d\r\n", g.topmost ? 1 : 0);
  t += b;
  swprintf_s(b, L"locked=%d\r\n", g.locked ? 1 : 0);
  t += b;
  swprintf_s(b, L"startup=%d\r\n", g.startup ? 1 : 0);
  t += b;
  swprintf_s(b, L"window=%d,%d,%d,%d\r\n", g.winX, g.winY, g.winW, g.winH);
  t += b;
  for (const auto& tl : g.tools) {
    wchar_t cbuf[16]{};
  swprintf_s(cbuf, L"%06X", (tl.color == CLR_INVALID) ? 0u : static_cast<unsigned>(tl.color & 0xFFFFFF));
  t += L"tool=" + Escape(tl.name) + L"|" + Escape(tl.exe) + L"|" + Escape(tl.args) + L"|" +
       Escape(tl.shortName) + L"|" + cbuf + L"\r\n";
  }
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
    t += L"tool=" + Escape(n.tool) + L"\r\n";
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
      else if (key == L"skin") {
        g.skin = -1;
        for (int i = 0; i < kSkinCount; ++i) {
          if (v == kSkins[i].id) g.skin = i;
        }
      }
      else if (key == L"font") {
        g.fontPick = -1;
        for (int i = 0; i < kFontCount; ++i) {
          if (v == kFonts[i].face) g.fontPick = i;
        }
      }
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
      } else if (key == L"tool") {
        size_t p1 = v.find(L'|');
        if (p1 != std::wstring::npos) {
          Tool tl;
          std::vector<std::wstring> parts;
          size_t start = 0;
          for (;;) {
            size_t bar = v.find(L'|', start);
            if (bar == std::wstring::npos) {
              parts.push_back(v.substr(start));
              break;
            }
            parts.push_back(v.substr(start, bar - start));
            start = bar + 1;
          }
          tl.name = Unescape(parts[0]);
          if (parts.size() > 1) tl.exe = Unescape(parts[1]);
          if (parts.size() > 2) tl.args = Unescape(parts[2]);
          if (parts.size() > 3) tl.shortName = Unescape(parts[3]);
          if (parts.size() > 4 && !parts[4].empty()) {
            unsigned rgb = static_cast<unsigned>(wcstoul(parts[4].c_str(), nullptr, 16));
            tl.color = RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
          }
          if (tl.args.empty()) tl.args = L"{path}";
          if (!tl.name.empty()) g.tools.push_back(tl);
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
      else if (key == L"tool") rec.tool = Unescape(val);
    }
  }
  if (!settings) commit();
}

int CALLBACK CountFaceProc(const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM lp) {
  *reinterpret_cast<bool*>(lp) = true;
  return 0;
}

bool FaceInstalled(const wchar_t* face) {
  if (!face || !*face) return false;
  HDC dc = GetDC(g.hwnd ? g.hwnd : nullptr);
  if (!dc) return false;
  LOGFONTW lf{};
  lf.lfCharSet = DEFAULT_CHARSET;
  wcscpy_s(lf.lfFaceName, face);
  bool found = false;
  EnumFontFamiliesExW(dc, &lf, CountFaceProc, reinterpret_cast<LPARAM>(&found), 0);
  ReleaseDC(g.hwnd ? g.hwnd : nullptr, dc);
  return found;
}

const wchar_t* PickedFace() {
  if (g.fontPick >= 0 && g.fontPick < kFontCount) return kFonts[g.fontPick].face;
  return nullptr;
}

const wchar_t* PickedTitleFace() {
  if (g.fontPick >= 0 && g.fontPick < kFontCount) return kFonts[g.fontPick].titleFace;
  return nullptr;
}

const wchar_t* FontName(int i) {
  if (i < 0 || i >= kFontCount) return L"";
  return g.lang == Lang::En ? kFonts[i].nameEn : kFonts[i].nameZh;
}

void CreateFontForDpi() {
  for (HFONT* f : {&g.font, &g.fontSmall, &g.fontTitle, &g.fontMono}) {
    if (*f) {
      DeleteObject(*f);
      *f = nullptr;
    }
  }
  const wchar_t* uiFaces[] = {
      L"DengXian",
      L"Microsoft YaHei UI",
      L"Microsoft YaHei",
      L"Noto Sans SC",
      L"MiSans",
      L"HarmonyOS Sans SC",
      L"PingFang SC",
      L"Alibaba PuHuiTi 3.0",
      L"Source Han Sans SC",
  };
  const wchar_t* monoFaces[] = {
      L"Cascadia Mono",
      L"Consolas",
      L"Courier New",
  };
  std::vector<std::pair<std::wstring, bool>> known;
  auto installed = [&](const wchar_t* face) {
    for (const auto& k : known) {
      if (k.first == face) return k.second;
    }
    bool found = FaceInstalled(face);
    known.push_back({face, found});
    return found;
  };
  auto make = [&](const wchar_t* const* faces, int count, int px, LONG weight) {
    LOGFONTW lf{};
    lf.lfHeight = -MulDiv(px, g.dpi, 96);
    lf.lfWeight = weight;
    lf.lfQuality = CLEARTYPE_NATURAL_QUALITY;
    lf.lfCharSet = DEFAULT_CHARSET;
    for (int i = 0; i < count; ++i) {
      if (!faces[i] || !*faces[i]) continue;
      if (!installed(faces[i])) continue;
      wcscpy_s(lf.lfFaceName, faces[i]);
      if (HFONT font = CreateFontIndirectW(&lf)) return font;
    }
    wcscpy_s(lf.lfFaceName, L"Microsoft YaHei");
    return CreateFontIndirectW(&lf);
  };
  const wchar_t* face = PickedFace();
  if (face) {
    const wchar_t* one[1] = {face};
    g.font = make(one, 1, 14, FW_NORMAL);
    g.fontSmall = make(one, 1, 12, FW_NORMAL);
    const wchar_t* tf = PickedTitleFace();
    if (tf && *tf) {
      const wchar_t* t[1] = {tf};
      g.fontTitle = make(t, 1, 16, FW_NORMAL);
    } else {
      g.fontTitle = make(one, 1, 16, FW_SEMIBOLD);
    }
  } else {
    g.font = make(uiFaces, 9, 14, FW_NORMAL);
    g.fontSmall = make(uiFaces, 9, 12, FW_NORMAL);
    g.fontTitle = make(uiFaces, 9, 16, FW_SEMIBOLD);
  }
  g.fontMono = make(monoFaces, 3, 12, FW_NORMAL);
  auto apply = [](HWND h, HFONT f) {
    if (h && f) SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(f), TRUE);
  };
  apply(g.search, g.font);
  apply(g.titleEd, g.fontTitle);
  apply(g.folderEd, g.fontMono);
  apply(g.bodyEd, g.font);
  apply(g.renameEd, g.font);
}

void CreateBrushes() {
  for (HBRUSH* b : {&g.brBg, &g.brWhite, &g.brSel, &g.brHover, &g.brLine, &g.brMuted,
                    &g.brDoing, &g.brPaused, &g.brDone, &g.brChange, &g.brAccent, &g.brField,
                    &g.brScroll, &g.brOnAccent}) {
    if (*b) {
      DeleteObject(*b);
      *b = nullptr;
    }
  }
  for (HPEN* p : {&g.penLine, &g.penAccent, &g.penMuted, &g.penText, &g.penOn, &g.penWhite}) {
    if (*p) {
      DeleteObject(*p);
      *p = nullptr;
    }
  }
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
  g.brAccent = CreateSolidBrush(kAccent);
  g.brField = CreateSolidBrush(kField);
  g.brScroll = CreateSolidBrush(kScroll);
  g.brOnAccent = CreateSolidBrush(kOnAccent);
  g.penLine = CreatePen(PS_SOLID, 1, kLine);
  g.penAccent = CreatePen(PS_SOLID, 2, kAccent);
  g.penNull = static_cast<HPEN>(GetStockObject(NULL_PEN));
  auto iconPen = [](COLORREF c) {
    LOGBRUSH lb{BS_SOLID, c, 0};
    return ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND | PS_JOIN_ROUND, 2, &lb, 0, nullptr);
  };
  g.penMuted = iconPen(kMuted);
  g.penText = iconPen(kText);
  g.penOn = iconPen(kAccent);
  g.penWhite = iconPen(kOnAccent);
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
  int pad = S(14);
  int ctrl = CtrlH();
  int y1 = S(12);
  HDC dc = GetDC(g.hwnd);
  HFONT old = static_cast<HFONT>(SelectObject(dc, g.font));
  std::wstring fl = FilterLabel();
  int newW = TextW(dc, Tr(StrNew)) + S(48);
  g.lay.addTheme = R(W - pad - newW, y1, newW, ctrl);
  g.lay.more = R(g.lay.addTheme.left - S(6) - ctrl, y1, ctrl, ctrl);

  int y2 = y1 + ctrl + S(10);
  int filtText = TextW(dc, fl.c_str());
  const Filter filtOpts[] = {Filter::All, Filter::Open, Filter::Doing,
                             Filter::Paused, Filter::Done, Filter::Changed};
  for (Filter f : filtOpts) filtText = Max(filtText, TextW(dc, Tr(FilterStr(f))));
  int filtW = filtText + S(70);
  g.lay.filter = R(W - pad - filtW, y2, filtW, ctrl);
  int sw = g.lay.filter.left - S(8) - pad;
  if (sw < S(40)) sw = S(40);
  g.lay.search = R(pad, y2, sw, ctrl);
  g.lay.treeTop = y2 + ctrl + S(10);

  int detailH = S(268);
  int minTree = S(72);
  if (H - g.lay.treeTop - detailH < minTree) {
    detailH = Max(S(210), H - g.lay.treeTop - minTree);
  }
  g.lay.detailTop = H - detailH;
  g.lay.treeBot = g.lay.detailTop;
  int treeH = Max(1, g.lay.treeBot - g.lay.treeTop);
  int content = static_cast<int>(g.rows.size()) * RowH();
  g.lay.needSb = content > treeH;
  int sbW = S(12);
  g.lay.treeRight = W - (g.lay.needSb ? sbW : 0);
  g.lay.scroll = R(W - sbW, g.lay.treeTop, sbW, treeH);

  const int cardInset = S(10);
  g.lay.detailCard = R(cardInset, g.lay.detailTop + S(10), W - cardInset * 2,
                       Max(S(120), H - g.lay.detailTop - S(20)));
  const int cpad = S(14);
  int x = g.lay.detailCard.left + cpad;
  int innerW = Max(S(40), g.lay.detailCard.right - cpad - x);
  int y = g.lay.detailCard.top + S(13);
  g.lay.titleLbl = R(x, y, innerW, S(14));
  y += S(16);
  g.lay.titleEd = R(x, y, innerW, ctrl);
  y += ctrl + S(14);
  g.lay.folderLbl = R(x, y, innerW, S(14));
  y += S(16);
  int gap = S(6);
  int sq = S(30);
  g.lay.folderEd = R(x, y, Max(S(40), innerW - sq * 2 - gap * 2), ctrl);
  g.lay.toolBtn = R(g.lay.folderEd.right + gap, y + (ctrl - sq) / 2, sq, sq);
  g.lay.folderBtn = R(g.lay.toolBtn.right + gap, y + (ctrl - sq) / 2, sq, sq);
  y += ctrl + S(14);
  g.lay.bodyLbl = R(x, y, Max(S(40), innerW - S(42)), S(14));
  g.lay.bodyLock = R(x + innerW - S(36), y - S(3), S(36), S(20));
  y += S(17);
  g.lay.bodyEd = R(x, y, innerW, Max(RowH(), g.lay.detailCard.bottom - S(13) - y));
  g.lay.bodyScroll = R(g.lay.bodyEd.right - S(8) - S(6), g.lay.bodyEd.top + S(4), S(6),
                       Max(S(12), g.lay.bodyEd.bottom - g.lay.bodyEd.top - S(8)));

  int ew = TextW(dc, Tr(StrAddTheme)) + S(52);
  int eh = S(34);
  int ex = Max(pad, (W - ew) / 2);
  int ey = g.lay.treeTop + Max(S(48), (treeH - eh) / 2);
  g.lay.emptyBtn = R(ex, ey, ew, eh);

  SelectObject(dc, old);
  ReleaseDC(g.hwnd, dc);
}

void ClampScroll() {
  int content = static_cast<int>(g.rows.size()) * RowH();
  int view = Max(1, g.lay.treeBot - g.lay.treeTop);
  int maxY = Max(0, content - view);
  if (g.scrollY < 0) g.scrollY = 0;
  if (g.scrollY > maxY) g.scrollY = maxY;
}

void InvalidateAll();

int TreeViewH() { return Max(1, g.lay.treeBot - g.lay.treeTop); }

int TreeContentH() { return static_cast<int>(g.rows.size()) * RowH(); }

int ScrollThumbH() {
  int view = TreeViewH();
  int content = TreeContentH();
  if (content <= view) return 0;
  return Max(S(32), MulDiv(view, view, content));
}

int ScrollThumbTop() {
  int view = TreeViewH();
  int content = TreeContentH();
  int th = ScrollThumbH();
  if (th <= 0) return g.lay.treeTop;
  int trackTop = g.lay.treeTop + S(4);
  int trackH = Max(1, view - S(8));
  int maxScroll = Max(1, content - view);
  return trackTop + MulDiv(g.scrollY, trackH - th, maxScroll);
}

void ScrollToThumbY(int y) {
  int view = TreeViewH();
  int content = TreeContentH();
  int th = ScrollThumbH();
  if (th <= 0) return;
  int trackTop = g.lay.treeTop + S(4);
  int trackH = Max(1, view - S(8));
  int maxScroll = Max(1, content - view);
  int rel = y - g.sbGrab - trackTop;
  g.scrollY = MulDiv(rel, maxScroll, Max(1, trackH - th));
  ClampScroll();
  InvalidateAll();
}

int BodyLineH() {
  if (!g.bodyEd || !g.font) return S(16);
  HDC dc = GetDC(g.bodyEd);
  HFONT old = static_cast<HFONT>(SelectObject(dc, g.font));
  TEXTMETRICW tm{};
  GetTextMetricsW(dc, &tm);
  SelectObject(dc, old);
  ReleaseDC(g.bodyEd, dc);
  return Max(1, tm.tmHeight + tm.tmExternalLeading);
}

int BodyTotalLines() {
  if (!g.bodyEd) return 0;
  return static_cast<int>(SendMessageW(g.bodyEd, EM_GETLINECOUNT, 0, 0));
}

int BodyVisibleLines() {
  if (!g.bodyEd) return 1;
  RECT fr{};
  SendMessageW(g.bodyEd, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&fr));
  int h = fr.bottom - fr.top;
  if (h <= 0) {
    RECT c{};
    GetClientRect(g.bodyEd, &c);
    h = c.bottom - c.top;
  }
  return Max(1, h / BodyLineH());
}

int BodyFirstLine() {
  if (!g.bodyEd) return 0;
  return static_cast<int>(SendMessageW(g.bodyEd, EM_GETFIRSTVISIBLELINE, 0, 0));
}

bool BodyOverflow() { return BodyTotalLines() > BodyVisibleLines(); }

int BodyThumbH() {
  int vis = BodyVisibleLines();
  int total = BodyTotalLines();
  if (total <= vis) return 0;
  int trackH = g.lay.bodyScroll.bottom - g.lay.bodyScroll.top;
  if (trackH <= 0) return 0;
  return Min(trackH, Max(S(28), MulDiv(vis, trackH, total)));
}

int BodyThumbTop() {
  int th = BodyThumbH();
  if (th <= 0) return g.lay.bodyScroll.top;
  int trackH = g.lay.bodyScroll.bottom - g.lay.bodyScroll.top;
  int maxFirst = Max(1, BodyTotalLines() - BodyVisibleLines());
  int rel = MulDiv(BodyFirstLine(), Max(0, trackH - th), maxFirst);
  if (rel < 0) rel = 0;
  if (rel > trackH - th) rel = trackH - th;
  return g.lay.bodyScroll.top + rel;
}

void BodyScrollBy(int lines) {
  if (!g.bodyEd || lines == 0) return;
  SendMessageW(g.bodyEd, EM_LINESCROLL, 0, lines);
  InvalidateAll();
}

void BodyScrollToY(int y) {
  int th = BodyThumbH();
  if (th <= 0) return;
  int trackH = g.lay.bodyScroll.bottom - g.lay.bodyScroll.top;
  int maxFirst = Max(0, BodyTotalLines() - BodyVisibleLines());
  int rel = y - g.bodySbGrab - g.lay.bodyScroll.top;
  int target = MulDiv(rel, maxFirst, Max(1, trackH - th));
  if (target < 0) target = 0;
  if (target > maxFirst) target = maxFirst;
  BodyScrollBy(target - BodyFirstLine());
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
  int insetL = S(30);
  int insetR = S(10);
  int insetV = S(6);
  MoveWindow(g.search, s.left + insetL, s.top + insetV,
             Max(1, s.right - s.left - insetL - insetR),
             Max(1, s.bottom - s.top - insetV * 2), TRUE);
  bool show = g.sel != 0 && Find(g.sel) != nullptr;
  ShowWindow(g.titleEd, show ? SW_SHOW : SW_HIDE);
  ShowWindow(g.folderEd, show ? SW_SHOW : SW_HIDE);
  ShowWindow(g.bodyEd, show ? SW_SHOW : SW_HIDE);
  if (show) {
    RECT t = g.lay.titleEd;
    RECT f = g.lay.folderEd;
    RECT b = g.lay.bodyEd;
    int px = S(9);
    int py = S(4);
    int ih = Max(1, t.bottom - t.top - py * 2);
    MoveWindow(g.titleEd, t.left + px, t.top + py, Max(1, t.right - t.left - px * 2), ih, TRUE);
    MoveWindow(g.folderEd, f.left + px, f.top + py, Max(1, f.right - f.left - px * 2), ih, TRUE);
    int bodyRight = (b.right - g.lay.bodyScroll.left) + S(6);
    MoveWindow(g.bodyEd, b.left + px, b.top + py, Max(1, b.right - b.left - px - bodyRight),
               Max(1, b.bottom - b.top - py * 2), TRUE);
  }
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
  int rowH = RowH();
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
  int rowH = RowH();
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
  int rowH = RowH();
  int top = g.lay.treeTop + idx * rowH - g.scrollY;
  int right = g.lay.treeRight;
  gm.row = R(0, top, right, rowH);
  int x = S(10) + r.depth * S(18);
  gm.arrow = R(x, top + (rowH - S(16)) / 2, S(16), S(16));
  if (r.type == RowType::DoneHead) {
    gm.hasArrow = true;
    gm.title = R(x + S(20), top, Max(0, right - S(10) - (x + S(20))), rowH);
    return gm;
  }
  Node* n = Find(r.id);
  if (!n) return gm;
  gm.hasArrow = HasChild(n->id);
  x += S(20);
  int dot = S(7);
  const wchar_t* st = StatusText(n->status);
  int stw = TextWF(dc, g.fontSmall, st);
  gm.status = R(x, top, dot + S(7) + stw, rowH);
  x += dot + S(7) + stw + S(12);

  gm.changed = n->updated > n->viewed;
  int cluster = right - S(10);
  if (gm.changed) {
    int d = S(7);
    gm.dot = R(cluster - d, top + (rowH - d) / 2, d, d);
    cluster -= S(14);
  }
  gm.hasFolder = !n->folder.empty();
  int bw = S(26);
  int by = top + (rowH - bw) / 2;
  const Tool* tool = FindTool(n->tool);
  if (tool) {
    int tw = TextWF(dc, g.fontSmall, ToolBadge(tool).c_str()) + S(20);
    if (tw > S(76)) tw = S(76);
    gm.hasBadge = true;
    gm.badge = R(cluster - tw, top + (rowH - S(18)) / 2, tw, S(18));
    cluster -= tw + S(4);
  }
  if (gm.hasFolder) {
    gm.folder = R(cluster - bw, by, bw, bw);
    cluster -= bw + S(2);
  }
  bool hover = g.hotRow == idx && !g.dragging;
  gm.hasAdd = hover && n->kind != Kind::Work;
  if (hover) {
    int abw = S(22);
    auto place = [&](RECT& rc) {
      rc = R(cluster - abw, by, abw, abw);
      cluster -= abw + S(1);
    };
    place(gm.ren);
    if (gm.hasAdd) place(gm.add);
  }
  gm.countN = (n->kind == Kind::Work || hover) ? 0 : CachedCount(n->id);
  int countW = 0;
  wchar_t cbuf[16]{};
  if (gm.countN > 0) {
    swprintf_s(cbuf, L"%d", gm.countN);
    countW = TextWF(dc, g.fontSmall, cbuf) + S(10);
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
  int idx = y / RowH();
  if (idx < 0 || idx >= static_cast<int>(g.rows.size())) return -1;
  return idx;
}

Hit HitTest(POINT pt) {
  Hit h{};
  if (g.lay.needSb && PtInRect(&g.lay.scroll, pt)) {
    int th = ScrollThumbH();
    int top = ScrollThumbTop();
    h.kind = (th > 0 && pt.y >= top && pt.y < top + th) ? HitKind::ScrollThumb
                                                       : HitKind::ScrollTrack;
    return h;
  }
  if (g.sel && Find(g.sel)) {
    if (BodyOverflow() && PtInRect(&g.lay.bodyScroll, pt)) {
      int th = BodyThumbH();
      int top = BodyThumbTop();
      h.kind = (th > 0 && pt.y >= top && pt.y < top + th) ? HitKind::BodyThumb
                                                         : HitKind::BodyTrack;
      return h;
    }
    if (PtInRect(&g.lay.bodyLock, pt)) {
      h.kind = HitKind::BodyLock;
      return h;
    }
  }
  if (g.lay.folderBtn.bottom > g.lay.folderBtn.top && PtInRect(&g.lay.folderBtn, pt) &&
      g.sel && Find(g.sel)) {
    h.kind = HitKind::FolderBtn;
    return h;
  }
  if (g.lay.toolBtn.bottom > g.lay.toolBtn.top && PtInRect(&g.lay.toolBtn, pt) &&
      g.sel && Find(g.sel)) {
    h.kind = HitKind::ToolBtn;
    return h;
  }
  if (g.lay.addTheme.bottom > g.lay.addTheme.top && PtInRect(&g.lay.addTheme, pt)) {
    h.kind = HitKind::NewTheme;
    return h;
  }
  if (PtInRect(&g.lay.more, pt)) { h.kind = HitKind::MoreBtn; return h; }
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
  if (gm.hasFolder && PtInRect(&gm.folder, pt)) { h.kind = HitKind::Folder; return h; }
  if (gm.hasArrow && PtInRect(&gm.arrow, pt)) { h.kind = HitKind::Arrow; return h; }
  if (PtInRect(&gm.status, pt)) { h.kind = HitKind::Status; return h; }
  if (PtInRect(&gm.title, pt)) { h.kind = HitKind::Title; return h; }
  h.kind = HitKind::Row;
  return h;
}

void LoadDetail() {
  g.suppress = true;
  g.bodyLocked = true;
  if (g.bodyEd) SendMessageW(g.bodyEd, EM_SETREADONLY, TRUE, 0);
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

void SetBodyLocked(bool locked) {
  if (!g.bodyEd) return;
  g.bodyLocked = locked;
  if (locked) {
    CommitDetail();
    SendMessageW(g.bodyEd, EM_SETREADONLY, TRUE, 0);
    if (GetFocus() == g.bodyEd) SetFocus(g.hwnd);
  } else {
    SendMessageW(g.bodyEd, EM_SETREADONLY, FALSE, 0);
    SetFocus(g.bodyEd);
    SendMessageW(g.bodyEd, EM_SETSEL, 0, -1);
    SendMessageW(g.bodyEd, EM_SCROLLCARET, 0, 0);
  }
  InvalidateAll();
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
  ThemeControl(g.renameEd);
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
  int rowH = RowH();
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
      int bh = CtrlH();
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
      ThemeControl(cancel);
      ThemeControl(ok);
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
    case WM_ERASEBKGND: {
      RECT c{};
      GetClientRect(h, &c);
      FillRect(reinterpret_cast<HDC>(w), &c, g.brBg);
      return 1;
    }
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

void AddToolFlow();
void EditToolFlow(int idx);
void DeleteToolFlow(int idx);
void ScanToolsFlow(HWND host);

void SetToolColorFlow(int idx) {
  if (idx < 0 || idx >= static_cast<int>(g.tools.size())) return;
  static const COLORREF kColors[] = {RGB(0x0E, 0x86, 0xD4), RGB(0x6E, 0x4F, 0xCB),
                                     RGB(0x2B, 0xA7, 0x74), RGB(0xD9, 0x7A, 0x2B),
                                     RGB(0xC0, 0x39, 0x7B), RGB(0x55, 0x5F, 0x6D)};
  static const wchar_t* kNames[] = {Tr(StrColorBlue),  Tr(StrColorPurple), Tr(StrColorGreen),
                                    Tr(StrColorOrange), Tr(StrColorPink),  Tr(StrColorGray)};
  HMENU m = CreatePopupMenu();
  for (int i = 0; i < 6; ++i) {
    UINT f = MF_STRING;
    if (g.tools[static_cast<size_t>(idx)].color == kColors[i]) f |= MF_CHECKED;
    AppendMenuW(m, f, static_cast<UINT_PTR>(i + 1), kNames[i]);
  }
  AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(m, MF_STRING, 7, Tr(StrCustomColor));
  POINT p{};
  GetCursorPos(&p);
  int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, g.hwnd, nullptr);
  DestroyMenu(m);
  COLORREF picked = CLR_INVALID;
  if (cmd >= 1 && cmd <= 6) {
    picked = kColors[cmd - 1];
  } else if (cmd == 7) {
    static COLORREF custom[16]{};
    CHOOSECOLORW cc{};
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = g.hwnd;
    cc.rgbResult = g.tools[static_cast<size_t>(idx)].color == CLR_INVALID
                       ? RGB(0x0E, 0x86, 0xD4)
                       : g.tools[static_cast<size_t>(idx)].color;
    cc.lpCustColors = custom;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (!ChooseColorW(&cc)) return;
    picked = cc.rgbResult;
    for (int i = 0; i < 16; ++i) {
      if (custom[i] == 0) {
        custom[i] = picked;
        break;
      }
    }
  }
  if (picked == CLR_INVALID) return;
  g.tools[static_cast<size_t>(idx)].color = picked;
  Save();
  Rebuild();
  Relayout();
  InvalidateAll();
}

struct ToolListModal {
  HWND hwnd = nullptr;
  bool alive = false;
  int sel = 0;
  int hotRow = -1;
  int hotBtn = -1;
  bool tracking = false;
  std::wstring status;
};

struct ToolListGeom {
  RECT card{};
  RECT status{};
  RECT row[32]{};
  int rowCount = 0;
  RECT btn[8]{};
};

ToolListGeom ToolListLayout(HWND h) {
  ToolListGeom gl{};
  RECT c{};
  GetClientRect(h, &c);
  const int pad = S(14);
  const int bh = S(30);
  int bw = (c.right - pad * 2 - S(6) * 7) / 8;
  if (bw > S(72)) bw = S(72);
  if (bw < S(44)) bw = S(44);
  const int gap = S(6);
  int by = c.bottom - pad - bh;
  int x = pad;
  for (int i = 0; i < 8; ++i) {
    gl.btn[i] = R(x, by, bw, bh);
    x += bw + gap;
  }
  const int sh = S(18);
  int sy = by - S(8) - sh;
  gl.status = R(pad + S(4), sy, Max(S(80), c.right - pad * 2 - S(8)), sh);
  gl.card = R(pad, pad, Max(S(80), c.right - pad * 2), Max(S(60), sy - S(4) - pad));
  int y = gl.card.top + S(6);
  int n = static_cast<int>(g.tools.size());
  if (n > 32) n = 32;
  for (int i = 0; i < n; ++i) {
    if (y + S(40) > gl.card.bottom - S(4)) {
      n = i;
      break;
    }
    gl.row[i] = R(gl.card.left + S(6), y, gl.card.right - gl.card.left - S(12), S(40));
    y += S(40);
  }
  gl.rowCount = n;
  return gl;
}

void ToolListMove(ToolListModal* st, int delta) {
  int n = static_cast<int>(g.tools.size());
  int dst = st->sel + delta;
  if (st->sel < 0 || st->sel >= n || dst < 0 || dst >= n) return;
  std::swap(g.tools[static_cast<size_t>(st->sel)], g.tools[static_cast<size_t>(dst)]);
  st->sel = dst;
  Save();
  Rebuild();
  InvalidateRect(st->hwnd, nullptr, FALSE);
}

void ToolListPaint(ToolListModal* st, HDC dc) {
  RECT c{};
  GetClientRect(st->hwnd, &c);
  FillRect(dc, &c, g.brBg);
  SetBkMode(dc, TRANSPARENT);
  ToolListGeom gm = ToolListLayout(st->hwnd);
  const int rad = SkinRadius();
  RoundFill(dc, gm.card, g.brWhite, g.penLine, rad);

  for (int i = 0; i < gm.rowCount; ++i) {
    const Tool& t = g.tools[static_cast<size_t>(i)];
    bool sel = i == st->sel;
    RECT band = gm.row[i];
    band.left += S(4);
    band.right -= S(4);
    if (sel) {
      RoundFill(dc, band, g.brSel, g.penNull, Max(S(4), rad - S(4)));
      RECT bar{band.left, band.top + S(8), band.left + S(3), band.bottom - S(8)};
      RoundFill(dc, bar, g.brAccent, g.penNull, S(3));
    } else if (i == st->hotRow) {
      RoundFill(dc, band, g.brHover, g.penNull, Max(S(4), rad - S(4)));
    }
    int mid = (gm.row[i].top + gm.row[i].bottom) / 2;
    std::wstring badge = ToolBadge(&t);
    int bwid = TextWF(dc, g.fontSmall, badge.c_str()) + S(16);
    RECT chip{gm.row[i].left + S(12), mid - S(9), gm.row[i].left + S(12) + bwid, mid + S(9)};
    COLORREF tc = ToolColor(&t);
    HBRUSH tb = CreateSolidBrush(tc);
    RoundFill(dc, chip, tb, g.penNull, S(5));
    DeleteObject(tb);
    int lum = (GetRValue(tc) * 299 + GetGValue(tc) * 587 + GetBValue(tc) * 114) / 1000;
    TextInF(dc, chip, badge.c_str(), lum > 150 ? RGB(0x11, 0x14, 0x18) : RGB(0xFF, 0xFF, 0xFF),
            DT_CENTER, g.fontSmall);

    RECT nm = gm.row[i];
    nm.left = chip.right + S(12);
    nm.right = gm.row[i].right - S(12);
    int nameW = TextW(dc, t.name.c_str());
    RECT nmr = nm;
    nmr.right = Min(nm.left + nameW + S(8), nm.right);
    TextIn(dc, nmr, t.name.c_str(), kText, DT_LEFT | DT_END_ELLIPSIS);
    RECT ex = nm;
    ex.left = nmr.right + S(6);
    TextInF(dc, ex, t.exe.c_str(), kMuted, DT_LEFT | DT_END_ELLIPSIS | DT_PATH_ELLIPSIS,
            g.fontMono);
  }
  if (gm.rowCount == 0) {
    RECT hint = gm.card;
    hint.top += S(24);
    TextIn(dc, hint, Tr(StrNoTools), kMuted, DT_CENTER);
  }

  wchar_t cbuf[64];
  swprintf_s(cbuf, Tr(StrToolCount), static_cast<int>(g.tools.size()));
  TextInF(dc, gm.status, cbuf, kMuted, DT_RIGHT, g.fontSmall);
  bool hasStatus = !st->status.empty();
  RECT line = gm.status;
  if (hasStatus) {
    int mid = (line.top + line.bottom) / 2;
    RECT dot{line.left, mid - S(2), line.left + S(4), mid + S(2)};
    RoundFill(dc, dot, g.brAccent, g.penNull, S(2));
    line.left += S(10);
  }
  TextInF(dc, line, hasStatus ? st->status.c_str() : Tr(StrToolHintBar),
          hasStatus ? kAccent : kMuted, DT_LEFT | DT_END_ELLIPSIS, g.fontSmall);

  const wchar_t* kLabels[] = {Tr(StrToolAdd),    Tr(StrToolEdit),   Tr(StrToolDelete),
                              Tr(StrMoveUp),     Tr(StrMoveDown),   Tr(StrToolColor),
                              Tr(StrScan),       Tr(StrClose)};
  for (int i = 0; i < 8; ++i) {
    bool primary = i == 0;
    bool hot = i == st->hotBtn;
    HBRUSH fill = primary ? g.brAccent : (hot ? g.brHover : g.brWhite);
    HPEN pen = primary ? g.penNull : (hot ? g.penAccent : g.penLine);
    RoundFill(dc, gm.btn[i], fill, pen, Max(S(6), rad - S(2)));
    TextInF(dc, gm.btn[i], kLabels[i], primary ? kOnAccent : (hot ? kAccent : kText), DT_CENTER,
            g.fontSmall);
  }
}

LRESULT CALLBACK ToolListProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  ToolListModal* st = reinterpret_cast<ToolListModal*>(GetWindowLongPtrW(h, GWLP_USERDATA));
  switch (m) {
    case WM_CREATE: {
      auto* cs = reinterpret_cast<CREATESTRUCTW*>(l);
      st = reinterpret_cast<ToolListModal*>(cs->lpCreateParams);
      SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));
      st->hwnd = h;
      return 0;
    }
    case WM_PAINT: {
      PAINTSTRUCT ps{};
      HDC dc = BeginPaint(h, &ps);
      RECT c{};
      GetClientRect(h, &c);
      int w = Max(1, c.right);
      int hh = Max(1, c.bottom);
      static HDC mem = nullptr;
      static HBITMAP bmp = nullptr;
      static int mw = 0, mh = 0;
      if (!mem) mem = CreateCompatibleDC(dc);
      if (!bmp || mw != w || mh != hh) {
        if (bmp) DeleteObject(bmp);
        bmp = CreateCompatibleBitmap(dc, w, hh);
        mw = w;
        mh = hh;
      }
      HGDIOBJ old = SelectObject(mem, bmp);
      if (st) ToolListPaint(st, mem);
      BitBlt(dc, 0, 0, w, hh, mem, 0, 0, SRCCOPY);
      SelectObject(mem, old);
      EndPaint(h, &ps);
      return 0;
    }
    case WM_ERASEBKGND:
      return 1;
    case WM_MOUSEMOVE: {
      if (!st) break;
      POINT pt{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
      ToolListGeom gm = ToolListLayout(h);
      int hr = -1;
      for (int i = 0; i < gm.rowCount; ++i) {
        if (PtInRect(&gm.row[i], pt)) hr = i;
      }
      int hb = -1;
      for (int i = 0; i < 8; ++i) {
        if (PtInRect(&gm.btn[i], pt)) hb = i;
      }
      if (hr != st->hotRow || hb != st->hotBtn) {
        st->hotRow = hr;
        st->hotBtn = hb;
        InvalidateRect(h, nullptr, FALSE);
      }
      if (!st->tracking) {
        TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, h, 0};
        TrackMouseEvent(&tme);
        st->tracking = true;
      }
      return 0;
    }
    case WM_MOUSELEAVE:
      if (st) {
        st->tracking = false;
        st->hotRow = -1;
        st->hotBtn = -1;
        InvalidateRect(h, nullptr, FALSE);
      }
      return 0;
    case WM_LBUTTONDOWN: {
      if (!st) break;
      POINT pt{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
      ToolListGeom gm = ToolListLayout(h);
      for (int i = 0; i < gm.rowCount; ++i) {
        if (PtInRect(&gm.row[i], pt)) {
          st->sel = i;
          InvalidateRect(h, nullptr, FALSE);
          return 0;
        }
      }
      for (int i = 0; i < 8; ++i) {
        if (!PtInRect(&gm.btn[i], pt)) continue;
        int sel = st->sel;
        if (i != 6) st->status.clear();
        switch (i) {
          case 0:
            AddToolFlow();
            break;
          case 1:
            if (sel >= 0 && sel < static_cast<int>(g.tools.size())) EditToolFlow(sel);
            break;
          case 2:
            if (sel >= 0 && sel < static_cast<int>(g.tools.size())) DeleteToolFlow(sel);
            break;
          case 3:
            ToolListMove(st, -1);
            break;
          case 4:
            ToolListMove(st, 1);
            break;
          case 5:
            if (sel >= 0 && sel < static_cast<int>(g.tools.size())) SetToolColorFlow(sel);
            break;
          case 6:
            ScanToolsFlow(h);
            break;
          case 7:
            st->alive = false;
            DestroyWindow(h);
            return 0;
          default:
            break;
        }
        if (st->sel >= static_cast<int>(g.tools.size())) {
          st->sel = Max(0, static_cast<int>(g.tools.size()) - 1);
        }
        InvalidateRect(h, nullptr, FALSE);
        return 0;
      }
      return 0;
    }
    case WM_LBUTTONDBLCLK: {
      if (!st) break;
      POINT pt{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
      ToolListGeom gm = ToolListLayout(h);
      for (int i = 0; i < gm.rowCount; ++i) {
        if (!PtInRect(&gm.row[i], pt)) continue;
        st->sel = i;
        EditToolFlow(i);
        InvalidateRect(h, nullptr, FALSE);
        return 0;
      }
      return 0;
    }
    case WM_KEYDOWN: {
      if (!st) break;
      int n = static_cast<int>(g.tools.size());
      if (w == VK_DOWN && n > 0) {
        st->sel = Min(st->sel + 1, n - 1);
        InvalidateRect(h, nullptr, FALSE);
        return 0;
      }
      if (w == VK_UP && n > 0) {
        st->sel = Max(0, st->sel - 1);
        InvalidateRect(h, nullptr, FALSE);
        return 0;
      }
      if (w == VK_RETURN && st->sel >= 0 && st->sel < n) {
        EditToolFlow(st->sel);
        InvalidateRect(h, nullptr, FALSE);
        return 0;
      }
      if (w == VK_DELETE && st->sel >= 0 && st->sel < n) {
        DeleteToolFlow(st->sel);
        st->sel = Max(0, Min(st->sel, static_cast<int>(g.tools.size()) - 1));
        InvalidateRect(h, nullptr, FALSE);
        return 0;
      }
      break;
    }
    case WM_CLOSE:
      if (st) st->alive = false;
      DestroyWindow(h);
      return 0;
    default: break;
  }
  return DefWindowProcW(h, m, w, l);
}

void ShowToolManager() {
  static bool registered = false;
  if (!registered) {
    WNDCLASSW wc{};
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = ToolListProc;
    wc.hInstance = g.inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = g.brBg;
    wc.lpszClassName = L"WorkpinToolList";
    RegisterClassW(&wc);
    registered = true;
  }
  ToolListModal st;
  st.alive = true;
  EnableWindow(g.hwnd, FALSE);
  RECT pr{};
  GetWindowRect(g.hwnd, &pr);
  int w = S(560);
  int h = S(420);
  int x = pr.left + ((pr.right - pr.left) - w) / 2;
  int y = pr.top + ((pr.bottom - pr.top) - h) / 2;
  RECT wa{};
  if (SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0) && wa.right > wa.left) {
    if (x + w > wa.right) x = wa.right - w;
    if (y + h > wa.bottom) y = wa.bottom - h;
    if (x < wa.left) x = wa.left;
    if (y < wa.top) y = wa.top;
  }
  HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME, L"WorkpinToolList", Tr(StrManageTools),
                             WS_POPUP | WS_CAPTION | WS_SYSMENU, x, y, w, h, g.hwnd, nullptr, g.inst,
                             &st);
  if (!dlg) {
    EnableWindow(g.hwnd, TRUE);
    return;
  }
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
      st.alive = false;
      DestroyWindow(dlg);
      continue;
    }
    if (!IsDialogMessageW(dlg, &msg)) {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
    if (!IsWindow(dlg)) break;
  }
  EnableWindow(g.hwnd, TRUE);
  SetForegroundWindow(g.hwnd);
  Relayout();
  InvalidateAll();
}

void ShowMoreMenu() {
  HMENU m = CreatePopupMenu();
  AppendMenuW(m, MF_STRING, 1, Tr(StrCollapseAll));
  AppendMenuW(m, MF_STRING, 2, Tr(StrExpandAll));
  AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(m, MF_STRING | (g.topmost ? MF_CHECKED : 0), 3, Tr(StrPin));
  AppendMenuW(m, MF_STRING | (g.locked ? MF_CHECKED : 0), 4, Tr(StrLock));
  AppendMenuW(m, MF_STRING, 5, Tr(StrLang));
  AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(m, MF_STRING, 6, Tr(StrManageTools));
  HMENU fonts = CreatePopupMenu();
  AppendMenuW(fonts, MF_STRING | (g.fontPick < 0 ? MF_CHECKED : 0), 20, Tr(StrFontAuto));
  for (int i = 0; i < kFontCount; ++i) {
    if (!FaceInstalled(kFonts[i].face)) continue;
    AppendMenuW(fonts, MF_STRING | (g.fontPick == i ? MF_CHECKED : 0),
                static_cast<UINT_PTR>(21 + i), FontName(i));
  }
  AppendMenuW(m, MF_POPUP, reinterpret_cast<UINT_PTR>(fonts), Tr(StrFont));
  HMENU skins = CreatePopupMenu();
  AppendMenuW(skins, MF_STRING | (g.skin < 0 ? MF_CHECKED : 0), 10, Tr(StrThemeAuto));
  for (int i = 0; i < kSkinCount; ++i) {
    AppendMenuW(skins, MF_STRING | (g.skin == i ? MF_CHECKED : 0), static_cast<UINT_PTR>(11 + i),
                SkinName(i));
  }
  AppendMenuW(m, MF_POPUP, reinterpret_cast<UINT_PTR>(skins), Tr(StrTheme));
  POINT p{g.lay.more.left, g.lay.more.bottom};
  ClientToScreen(g.hwnd, &p);
  int cmd =
      TrackPopupMenu(m, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN, p.x, p.y, 0, g.hwnd, nullptr);
  DestroyMenu(m);
  switch (cmd) {
    case 1: SetAllCollapsed(true); return;
    case 2: SetAllCollapsed(false); return;
    case 3: ToggleTopmost(); return;
    case 4: ToggleLock(); return;
    case 5: ToggleLang(); return;
    case 6: ShowToolManager(); return;
    case 10: SetSkin(-1); return;
    case 20: SetFontPick(-1); return;
    default: break;
  }
  if (cmd >= 11 && cmd < 11 + kSkinCount) {
    SetSkin(cmd - 11);
    return;
  }
  if (cmd >= 21 && cmd < 21 + kFontCount) SetFontPick(cmd - 21);
}

void ShowContextMenu(uint32_t id, POINT screen) {
  Node* n = Find(id);
  if (!n) return;
  HMENU m = CreatePopupMenu();
  AppendMenuW(m, MF_STRING, 1, Tr(StrRename));
  if (n->kind != Kind::Work) AppendMenuW(m, MF_STRING, 2, Tr(StrAdd));
  AppendMenuW(m, MF_STRING, 3, Tr(StrDelete));
  AppendMenuW(m, MF_STRING, 4, Tr(StrCopy));
  if (!n->folder.empty()) {
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    HMENU sub = CreatePopupMenu();
    AppendMenuW(sub, MF_STRING | (n->tool.empty() ? MF_CHECKED : 0), 20, Tr(StrExplorer));
    for (int i = 0; i < static_cast<int>(g.tools.size()); ++i) {
      const Tool& tl = g.tools[static_cast<size_t>(i)];
      UINT f = MF_STRING;
      if (n->tool == tl.name) f |= MF_CHECKED;
      AppendMenuW(sub, f, static_cast<UINT_PTR>(21 + i), tl.name.c_str());
    }
    AppendMenuW(m, MF_POPUP, reinterpret_cast<UINT_PTR>(sub), Tr(StrOpenWith));
  }
  int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, screen.x, screen.y, 0, g.hwnd, nullptr);
  DestroyMenu(m);
  if (cmd == 1) BeginRename(id);
  else if (cmd == 2) {
    Kind k = (n->kind == Kind::Theme) ? Kind::Project : Kind::Work;
    AddNode(id, k);
  } else if (cmd == 3) DeleteId(id);
  else if (cmd == 4) CopyTitle(id);
  else if (cmd >= 20 && cmd <= 20 + static_cast<int>(g.tools.size())) {
    Node* t = Find(id);
    if (!t) return;
    t->tool = (cmd == 20) ? std::wstring() : g.tools[static_cast<size_t>(cmd - 21)].name;
    t->updated = NowMs();
    Save();
    Rebuild();
    Relayout();
    InvalidateAll();
    OpenNodeFolder(t);
  }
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
    int rowH = RowH();
    int y = i * rowH;
    int view = Max(1, g.lay.treeBot - g.lay.treeTop);
    if (y < g.scrollY) g.scrollY = y;
    else if (y + rowH > g.scrollY + view) g.scrollY = y + rowH - view;
    ClampScroll();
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

std::wstring OpenWithLabel(const Node* n) {
  const std::wstring name = (n && FindTool(n->tool)) ? n->tool : std::wstring(Tr(StrExplorer));
  return std::wstring(Tr(StrOpenWith)) + L": " + name;
}

void UpdateTip(POINT pt) {
  if (!g.tip || !g.hwnd) return;
  std::wstring text;
  if (!g.dragging) {
    switch (g.hot.kind) {
      case HitKind::NewTheme: text = Tr(StrNew); break;
      case HitKind::MoreBtn: text = Tr(StrMore); break;
      case HitKind::FilterBtn: text = FilterLabel(); break;
      case HitKind::Add: text = Tr(StrAdd); break;
      case HitKind::Rename: text = Tr(StrRename); break;
      case HitKind::Folder:
      case HitKind::FolderBtn:
      case HitKind::ToolBtn: {
        const Node* fn = Find(g.hot.id ? g.hot.id : g.sel);
        text = (fn && fn->folder.empty()) ? std::wstring(Tr(StrChooseFolder)) : OpenWithLabel(fn);
        break;
      }
      default: break;
    }
  }
  TOOLINFOW ti{};
  ti.cbSize = sizeof(ti);
  ti.hwnd = g.hwnd;
  ti.uId = 1;
  if (text.empty()) {
    if (g.tipOn) {
      SendMessageW(g.tip, TTM_TRACKACTIVATE, FALSE, reinterpret_cast<LPARAM>(&ti));
      g.tipOn = false;
    }
    return;
  }
  ti.lpszText = text.data();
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

RECT LockBox(RECT rc) {
  int w = S(18);
  int h = S(16);
  int cx = (rc.left + rc.right) / 2;
  int cy = (rc.top + rc.bottom) / 2;
  return RECT{cx - w / 2, cy - h / 2, cx - w / 2 + w, cy - h / 2 + h};
}

// 按 Font Awesome Free 6.7.2 solid lock / lock-open（CC BY 4.0, Fonticons, Inc.）的轮廓复刻：
// 锁体 14 宽，锁梁外径 9、内径 5。关闭时锁梁居中压在锁体上；
// 打开时锁梁整体右移，右腿落在锁体右侧之外并带圆头。
void DrawLock(HDC dc, RECT rc, HBRUSH fill, bool closed) {
  auto px = [&](double v) {
    return rc.left + static_cast<int>((rc.right - rc.left) * v / 18.0 + 0.5);
  };
  auto py = [&](double v) {
    return rc.top + static_cast<int>((rc.bottom - rc.top) * v / 16.0 + 0.5);
  };
  HBRUSH oldB = static_cast<HBRUSH>(SelectObject(dc, fill));
  HPEN oldP = static_cast<HPEN>(SelectObject(dc, g.penNull));

  double bx0 = closed ? 2.0 : 0.0;
  double bx1 = closed ? 16.0 : 14.0;
  RoundRect(dc, px(bx0), py(6), px(bx1), py(16), px(bx0 + 4) - px(bx0), py(10) - py(6));

  const double cx = closed ? 9.0 : 13.5;
  const double cy = 4.5;
  const double ro = 4.5;
  const double ri = 2.5;
  constexpr double kPi = 3.14159265358979323846;
  constexpr int kSeg = 24;
  POINT pts[kSeg * 2 + 2]{};
  int n = 0;
  for (int i = 0; i <= kSeg; ++i) {
    double a = kPi * (1.0 + static_cast<double>(i) / kSeg);
    pts[n++] = POINT{px(cx + ro * std::cos(a)), py(cy + ro * std::sin(a))};
  }
  for (int i = kSeg; i >= 0; --i) {
    double a = kPi * (1.0 + static_cast<double>(i) / kSeg);
    pts[n++] = POINT{px(cx + ri * std::cos(a)), py(cy + ri * std::sin(a))};
  }
  Polygon(dc, pts, n);

  RECT legL{px(cx - ro), py(cy), px(cx - ri), py(6)};
  RECT legR{px(cx + ri), py(cy), px(cx + ro), py(6)};
  FillRect(dc, &legL, fill);
  FillRect(dc, &legR, fill);
  if (!closed) Ellipse(dc, px(cx + ri), py(5), px(cx + ro), py(7));

  SelectObject(dc, oldP);
  SelectObject(dc, oldB);
}

void DrawFolder(HDC dc, RECT rc, HPEN pen) {
  const int tab[] = {2, 6, 2, 4, 7, 4, 9, 6};
  const int body[] = {2, 6, 14, 6, 14, 13, 2, 13, 2, 6};
  Poly(dc, pen, rc, tab, 4);
  Poly(dc, pen, rc, body, 5);
}

void DrawRun(HDC dc, RECT rc, HPEN pen) {
  const int box[] = {3, 4, 13, 4, 13, 13, 3, 13, 3, 4};
  const int tri[] = {6, 6, 6, 11, 10, 8, 6, 6};
  Poly(dc, pen, rc, box, 5);
  Poly(dc, pen, rc, tri, 4);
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

void TextInF(HDC dc, RECT rc, const wchar_t* s, COLORREF c, UINT fmt, HFONT f) {
  if (!f) {
    TextIn(dc, rc, s, c, fmt);
    return;
  }
  HFONT old = static_cast<HFONT>(SelectObject(dc, f));
  TextIn(dc, rc, s, c, fmt);
  SelectObject(dc, old);
}

void PaintRow(HDC dc, int idx) {
  Geom gm = GeomOf(dc, idx);
  if (gm.row.bottom < g.lay.treeTop || gm.row.top > g.lay.treeBot) return;
  const Row& r = g.rows[idx];
  bool hot = idx == g.hotRow;
  bool selected = (r.type == RowType::Node && r.id == g.sel) ||
                  (r.type == RowType::DoneHead && idx == g.cursor);
  const int rad = SkinRadius() - S(2);
  if (r.type == RowType::Node && r.depth > 0 && !selected) {
    HPEN oldGuide = static_cast<HPEN>(SelectObject(dc, g.penLine));
    for (int dpt = 0; dpt < r.depth; ++dpt) {
      int gx = S(10) + dpt * S(18) + S(8);
      MoveToEx(dc, gx, gm.row.top, nullptr);
      LineTo(dc, gx, gm.row.bottom - 1);
    }
    SelectObject(dc, oldGuide);
  }
  RECT band = gm.row;
  band.left += S(6);
  band.right -= S(6);
  band.top += S(1);
  band.bottom -= S(1);
  if (selected) {
    RoundFill(dc, band, g.brSel, g.penNull, rad);
    RECT bar{gm.row.left + S(6), gm.row.top + S(9), gm.row.left + S(9), gm.row.bottom - S(9)};
    if (bar.bottom > bar.top) RoundFill(dc, bar, g.brAccent, g.penNull, S(3));
  } else if (hot) {
    RoundFill(dc, band, g.brHover, g.penNull, rad);
  }

  if (r.type == RowType::DoneHead) {
    DrawChevron(dc, gm.arrow, DoneIsOpen(r.id));
    wchar_t buf[64];
    swprintf_s(buf, Tr(StrDoneSection), r.doneCount);
    TextInF(dc, gm.title, buf, kMuted, DT_LEFT | DT_END_ELLIPSIS, g.fontSmall);
    return;
  }
  Node* n = Find(r.id);
  if (!n) return;
  if (gm.hasArrow) DrawChevron(dc, gm.arrow, !n->collapsed);
  int rowTop = gm.row.top;
  int rowBottom = gm.row.bottom;
  int d = S(7);
  int dy = rowTop + (rowBottom - rowTop - d) / 2;
  RECT dr{gm.status.left, dy, gm.status.left + d, dy + d};
  Dot(dc, dr, StatusBrush(n->status));
  RECT st = gm.status;
  st.left += d + S(7);
  TextInF(dc, st, StatusText(n->status), kMuted, DT_LEFT | DT_END_ELLIPSIS, g.fontSmall);
  const wchar_t* title = n->title.empty() ? Tr(StrUntitled) : n->title.c_str();
  bool dimmed = n->title.empty() || n->status == Status::Done;
  TextIn(dc, gm.title, title, dimmed ? kMuted : kText, DT_LEFT | DT_END_ELLIPSIS);
  if (gm.countN > 0) {
    wchar_t cbuf[16];
    swprintf_s(cbuf, L"%d", gm.countN);
    TextInF(dc, gm.count, cbuf, kMuted, DT_LEFT, g.fontSmall);
  }
  auto ibtn = [&](RECT rc, HitKind kind, int which) {
    if (rc.right <= rc.left) return;
    bool on = hot && g.hot.kind == kind;
    if (on) RoundFill(dc, rc, g.brHover, g.penNull, rad);
    HPEN pen = on ? g.penText : g.penMuted;
    RECT box = IconBox(rc);
    if (which == 0) DrawPlus(dc, box, pen);
    else DrawPencil(dc, box, pen);
  };
  if (gm.hasBadge) {
    const Tool* tl = FindTool(n->tool);
    COLORREF tc = ToolColor(tl);
    HBRUSH tb = CreateSolidBrush(tc);
    RoundFill(dc, gm.badge, tb, g.penNull, S(5));
    DeleteObject(tb);
    int lum = (GetRValue(tc) * 299 + GetGValue(tc) * 587 + GetBValue(tc) * 114) / 1000;
    TextInF(dc, gm.badge, ToolBadge(tl).c_str(),
            lum > 150 ? RGB(0x11, 0x14, 0x18) : RGB(0xFF, 0xFF, 0xFF), DT_CENTER, g.fontSmall);
  }
  if (gm.hasFolder) {
    bool on = hot && g.hot.kind == HitKind::Folder;
    if (on) RoundFill(dc, gm.folder, g.brHover, g.penNull, rad);
    bool bound = FindTool(n->tool) != nullptr;
    DrawFolder(dc, IconBox(gm.folder), (on || bound) ? g.penOn : g.penMuted);
  }
  if (gm.hasAdd) ibtn(gm.add, HitKind::Add, 0);
  if (gm.ren.right > gm.ren.left) ibtn(gm.ren, HitKind::Rename, 1);
  if (gm.changed) Dot(dc, gm.dot, g.brChange);
}

void PaintAll(HDC dc, const RECT& client) {
  FillRect(dc, &client, g.brBg);
  SetBkMode(dc, TRANSPARENT);
  const int rad = SkinRadius();
  const int btnRad = Max(S(6), rad - S(2));
  int brandMid = (g.lay.addTheme.top + g.lay.addTheme.bottom) / 2;
  RECT mark{S(15), brandMid - S(5), S(25), brandMid + S(5)};
  Dot(dc, mark, g.brAccent);
  RECT appRc = R(S(31), g.lay.addTheme.top, Max(S(40), g.lay.more.left - S(37)), CtrlH());
  TextInF(dc, appRc, Tr(StrApp), kText, DT_LEFT, g.fontTitle);

  bool newHot = g.hot.kind == HitKind::NewTheme;
  RoundFill(dc, g.lay.addTheme, newHot ? g.brAccent : g.brAccent, g.penNull, btnRad);
  RECT np{g.lay.addTheme.left + S(12), brandMid - S(7), g.lay.addTheme.left + S(26),
          brandMid + S(7)};
  DrawPlus(dc, np, g.penWhite);
  RECT nt = g.lay.addTheme;
  nt.left += S(30);
  TextInF(dc, nt, Tr(StrNew), kOnAccent, DT_LEFT, g.fontSmall);

  if (g.hot.kind == HitKind::MoreBtn) {
    RoundFill(dc, g.lay.more, g.brHover, g.penNull, btnRad);
  }
  int mx = (g.lay.more.left + g.lay.more.right) / 2;
  int my = (g.lay.more.top + g.lay.more.bottom) / 2;
  HPEN morePen = g.hot.kind == HitKind::MoreBtn ? g.penText : g.penMuted;
  HPEN oldMore = static_cast<HPEN>(SelectObject(dc, morePen));
  for (int i = -1; i <= 1; ++i) {
    MoveToEx(dc, mx + i * S(5), my, nullptr);
    LineTo(dc, mx + i * S(5), my + 1);
  }
  SelectObject(dc, oldMore);

  if (g.hot.kind == HitKind::FilterBtn) RoundFill(dc, g.lay.filter, g.brHover, g.penNull, btnRad);
  RECT fr = g.lay.filter;
  int fh = fr.bottom - fr.top;
  RECT funnel{fr.left + S(10), fr.top + (fh - S(16)) / 2, fr.left + S(26),
              fr.top + (fh - S(16)) / 2 + S(16)};
  DrawFunnel(dc, funnel, g.penMuted);
  RECT ftxt = fr;
  ftxt.left += S(32);
  ftxt.right -= S(26);
  TextInF(dc, ftxt, FilterLabel().c_str(), kText, DT_LEFT | DT_NOCLIP, g.fontSmall);
  RECT fch{fr.right - S(22), fr.top + (fh - S(16)) / 2, fr.right - S(6),
           fr.top + (fh - S(16)) / 2 + S(16)};
  DrawChevron(dc, fch, true);
  RoundFill(dc, g.lay.search, g.brWhite, g.penLine, rad);
  RECT mag{g.lay.search.left + S(10),
           g.lay.search.top + (g.lay.search.bottom - g.lay.search.top - S(16)) / 2,
           g.lay.search.left + S(26),
           g.lay.search.top + (g.lay.search.bottom - g.lay.search.top - S(16)) / 2 + S(16)};
  DrawSearch(dc, mag, g.penMuted);

  RECT line{0, g.lay.treeTop - 1, client.right, g.lay.treeTop};
  FillRect(dc, &line, g.brLine);
  RECT line2{0, g.lay.detailTop, client.right, g.lay.detailTop + 1};
  FillRect(dc, &line2, g.brLine);

  IntersectClipRect(dc, 0, g.lay.treeTop, g.lay.treeRight, g.lay.treeBot);
  if (g.nodes.empty()) {
    RECT hint = g.lay.emptyBtn;
    hint.top -= S(30);
    hint.bottom = g.lay.emptyBtn.top;
    hint.left = S(12);
    hint.right = client.right - S(12);
    TextIn(dc, hint, Tr(StrEmpty), kMuted, DT_CENTER);
    RoundFill(dc, g.lay.emptyBtn, g.brAccent, g.penNull, rad);
    RECT plus{g.lay.emptyBtn.left + S(14),
              g.lay.emptyBtn.top + (g.lay.emptyBtn.bottom - g.lay.emptyBtn.top - S(16)) / 2,
              g.lay.emptyBtn.left + S(30),
              g.lay.emptyBtn.top + (g.lay.emptyBtn.bottom - g.lay.emptyBtn.top - S(16)) / 2 + S(16)};
    DrawPlus(dc, plus, g.penWhite);
    RECT et = g.lay.emptyBtn;
    et.left += S(22);
    TextIn(dc, et, Tr(StrAddTheme), kOnAccent, DT_CENTER);
  } else if (g.rows.empty()) {
    RECT hint{S(12), g.lay.treeTop, client.right - S(12), g.lay.treeBot};
    TextIn(dc, hint, Tr(StrNoMatch), kMuted, DT_CENTER);
  } else {
    for (int i = 0; i < static_cast<int>(g.rows.size()); ++i) PaintRow(dc, i);
    if (g.dragging && g.dragMoved && g.dragMarkY >= g.lay.treeTop && g.dragMarkY <= g.lay.treeBot) {
      HPEN old = static_cast<HPEN>(SelectObject(dc, g.penAccent));
      MoveToEx(dc, S(10), g.dragMarkY, nullptr);
      LineTo(dc, g.lay.treeRight - S(10), g.dragMarkY);
      SelectObject(dc, old);
    }
  }
  SelectClipRgn(dc, nullptr);

  if (g.lay.needSb) {
    int th = ScrollThumbH();
    if (th > 0) {
      int top = ScrollThumbTop();
      RECT tb{g.lay.scroll.left + S(3), top, g.lay.scroll.left + S(9), top + th};
      RoundFill(dc, tb, g.brScroll, g.penNull, S(3));
    }
  }

  const int cardRad = rad + S(2);
  RoundFill(dc, g.lay.detailCard, g.brWhite, g.penLine, cardRad);
  TextInF(dc, g.lay.titleLbl, Tr(StrTitle), kMuted, DT_LEFT, g.fontSmall);
  TextInF(dc, g.lay.folderLbl, Tr(StrFolder), kMuted, DT_LEFT, g.fontSmall);
  TextInF(dc, g.lay.bodyLbl, Tr(StrBody), kMuted, DT_LEFT, g.fontSmall);

  HWND focus = GetFocus();
  bool tFocus = focus && focus == g.titleEd;
  bool fFocus = focus && focus == g.folderEd;
  bool bFocus = focus && focus == g.bodyEd;
  RoundFill(dc, g.lay.titleEd, g.brField, tFocus ? g.penAccent : g.penLine, rad);
  RoundFill(dc, g.lay.folderEd, g.brField, fFocus ? g.penAccent : g.penLine, rad);
  RoundFill(dc, g.lay.bodyEd, g.brField, bFocus ? g.penAccent : g.penLine, rad);

  if (!Find(g.sel)) {
    RECT hint = g.lay.titleEd;
    hint.left += S(9);
    TextIn(dc, hint, Tr(StrSelect), kMuted, DT_LEFT);
  } else {
    bool folderHot = g.hot.kind == HitKind::FolderBtn;
    if (folderHot) RoundFill(dc, g.lay.folderBtn, g.brHover, g.penNull, btnRad);
    DrawFolder(dc, IconBox(g.lay.folderBtn), g.penOn);
    bool toolHot = g.hot.kind == HitKind::ToolBtn;
    if (toolHot) RoundFill(dc, g.lay.toolBtn, g.brHover, g.penNull, btnRad);
    DrawRun(dc, IconBox(g.lay.toolBtn), toolHot ? g.penText : g.penMuted);
    bool lockHot = g.hot.kind == HitKind::BodyLock;
    if (g.bodyLocked) {
      RoundFill(dc, g.lay.bodyLock, g.brHover, lockHot ? g.penLine : g.penNull, S(10));
      DrawLock(dc, LockBox(g.lay.bodyLock), g.brMuted, true);
    } else {
      RoundFill(dc, g.lay.bodyLock, g.brAccent, g.penNull, S(10));
      DrawLock(dc, LockBox(g.lay.bodyLock), g.brOnAccent, false);
    }
    if (BodyOverflow()) {
      int th = BodyThumbH();
      if (th > 0) {
        int top = BodyThumbTop();
        RECT tb{g.lay.bodyScroll.left, top, g.lay.bodyScroll.right, top + th};
        RoundFill(dc, tb, g.brScroll, g.penNull, S(6));
      }
    }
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

bool PickFolderDlg(std::wstring& out, HWND owner) {
  HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  bool uninit = (hr == S_OK);
  bool got = false;
  BROWSEINFOW bi{};
  bi.hwndOwner = owner;
  bi.lpszTitle = Tr(StrFolder);
  bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_EDITBOX;
  PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
  if (pidl) {
    wchar_t path[MAX_PATH]{};
    if (SHGetPathFromIDListW(pidl, path)) {
      out = path;
      got = true;
    }
    CoTaskMemFree(pidl);
  }
  if (uninit) CoUninitialize();
  return got;
}

void PickFolderInto() {
  if (!g.folderEd) return;
  std::wstring path;
  if (!PickFolderDlg(path, g.hwnd)) return;
  SetWindowTextW(g.folderEd, path.c_str());
  CommitDetail();
}

std::wstring JoinPath(const std::wstring& a, const std::wstring& b) {
  if (a.empty()) return b;
  if (b.empty()) return a;
  wchar_t last = a.back();
  if (last == L'\\' || last == L'/') return a + b;
  return a + L"\\" + b;
}

std::wstring FileStem(const std::wstring& path) {
  size_t slash = path.find_last_of(L"\\/");
  std::wstring name = (slash == std::wstring::npos) ? path : path.substr(slash + 1);
  size_t dot = name.find_last_of(L'.');
  if (dot != std::wstring::npos && dot > 0) name.resize(dot);
  return name;
}

std::wstring FileDesc(const std::wstring& exe) {
  if (exe.empty()) return {};
  DWORD dummy = 0;
  DWORD size = GetFileVersionInfoSizeW(exe.c_str(), &dummy);
  if (size == 0) return {};
  std::vector<BYTE> buf(size);
  if (!GetFileVersionInfoW(exe.c_str(), 0, size, buf.data())) return {};
  struct LangCp {
    WORD lang;
    WORD cp;
  };
  LangCp* tr = nullptr;
  UINT trLen = 0;
  if (!VerQueryValueW(buf.data(), L"\\VarFileInfo\\Translation", reinterpret_cast<void**>(&tr), &trLen) ||
      trLen < sizeof(LangCp)) {
    return {};
  }
  for (const wchar_t* key : {L"FileDescription", L"ProductName"}) {
    wchar_t sub[96];
    swprintf_s(sub, L"\\StringFileInfo\\%04x%04x\\%s", tr[0].lang, tr[0].cp, key);
    wchar_t* val = nullptr;
    UINT n = 0;
    if (VerQueryValueW(buf.data(), sub, reinterpret_cast<void**>(&val), &n) && val && n > 1) {
      std::wstring s = Trim(std::wstring(val, n - 1));
      if (!s.empty()) return s;
    }
  }
  return {};
}

std::wstring OnlyExeIn(const std::wstring& dir) {
  if (dir.empty()) return {};
  WIN32_FIND_DATAW fd{};
  HANDLE h = FindFirstFileW(JoinPath(dir, L"*.exe").c_str(), &fd);
  if (h == INVALID_HANDLE_VALUE) return {};
  std::wstring only;
  int n = 0;
  do {
    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
    if (n == 0) only = JoinPath(dir, fd.cFileName);
    ++n;
  } while (FindNextFileW(h, &fd));
  FindClose(h);
  return n == 1 ? only : std::wstring{};
}

std::wstring DetectExe(const std::wstring& dir) {
  if (dir.empty()) return {};
  static const wchar_t* kKnown[] = {
      L"Code.exe",
      L"bin\\devecostudio64.exe",
      L"bin\\devecostudio.exe",
      L"devecostudio64.exe",
      L"Common7\\IDE\\devenv.exe",
      L"devenv.exe",
      L"bin\\idea64.exe",
      L"bin\\pycharm64.exe",
      L"bin\\webstorm64.exe",
      L"bin\\goland64.exe",
      L"bin\\clion64.exe",
      L"bin\\rider64.exe",
      L"bin\\studio64.exe",
      L"bin\\Code.exe",
      L"bin\\sublime_text.exe",
      L"sublime_text.exe",
  };
  for (const wchar_t* rel : kKnown) {
    std::wstring p = JoinPath(dir, rel);
    if (GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES) return p;
  }
  for (const wchar_t* sub : {L"bin", L"Common7\\IDE", L"Microsoft VS Code"}) {
    std::wstring one = OnlyExeIn(JoinPath(dir, sub));
    if (!one.empty()) return one;
  }
  return OnlyExeIn(dir);
}

std::wstring UniqueToolName(const std::wstring& name) {
  if (FindToolIndex(name) < 0) return name;
  for (int i = 2; i < 100; ++i) {
    wchar_t suffix[16];
    swprintf_s(suffix, L" %d", i);
    std::wstring cand = name + suffix;
    if (FindToolIndex(cand) < 0) return cand;
  }
  return name;
}

std::wstring FindSln(const std::wstring& folder) {
  if (folder.empty()) return {};
  WIN32_FIND_DATAW fd{};
  HANDLE h = FindFirstFileW(JoinPath(folder, L"*.sln").c_str(), &fd);
  if (h == INVALID_HANDLE_VALUE) return {};
  std::wstring only;
  int n = 0;
  do {
    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
    if (n == 0) only = JoinPath(folder, fd.cFileName);
    ++n;
  } while (FindNextFileW(h, &fd));
  FindClose(h);
  return n == 1 ? only : std::wstring{};
}

std::wstring ExpandArgs(const std::wstring& tpl, const std::wstring& folder) {
  const std::wstring t = tpl.empty() ? std::wstring(L"\"{path}\"") : tpl;
  std::wstring out;
  out.reserve(t.size() + folder.size() * 2);
  std::wstring sln;
  bool slnDone = false;
  size_t i = 0;
  while (i < t.size()) {
    if (t.compare(i, 6, L"{path}") == 0) {
      out += folder;
      i += 6;
    } else if (t.compare(i, 5, L"{sln}") == 0) {
      if (!slnDone) {
        sln = FindSln(folder);
        if (sln.empty()) sln = folder;
        slnDone = true;
      }
      out += sln;
      i += 5;
    } else {
      out.push_back(t[i++]);
    }
  }
  return out;
}

std::wstring DefaultArgsFor(const std::wstring& exe) {
  if (Fold(FileStem(exe)) == L"devenv") return L"\"{sln}\"";
  return L"\"{path}\"";
}

void SyncArgsForExe(HWND argEd, const std::wstring& exe) {
  if (!argEd || exe.empty()) return;
  std::wstring cur = Trim(GetWinText(argEd));
  if (cur.empty() || cur == L"\"{path}\"") {
    SetWindowTextW(argEd, DefaultArgsFor(exe).c_str());
  }
}

void OpenNodeFolder(const Node* n) {
  if (!n || n->folder.empty()) return;
  const Tool* t = FindTool(n->tool);
  if (!t || t->exe.empty() || GetFileAttributesW(t->exe.c_str()) == INVALID_FILE_ATTRIBUTES) {
    OpenPath(n->folder);
    return;
  }
  std::wstring args = ExpandArgs(t->args, n->folder);
  std::wstring wd;
  DWORD attr = GetFileAttributesW(n->folder.c_str());
  if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY)) wd = n->folder;
  HINSTANCE r = ShellExecuteW(g.hwnd, L"open", t->exe.c_str(), args.c_str(),
                              wd.empty() ? nullptr : wd.c_str(), SW_SHOWNORMAL);
  if (reinterpret_cast<INT_PTR>(r) <= 32) OpenPath(n->folder);
}

std::wstring EnvDir(const wchar_t* var) {
  wchar_t buf[MAX_PATH]{};
  DWORD n = GetEnvironmentVariableW(var, buf, MAX_PATH);
  return n > 0 ? std::wstring(buf, n) : std::wstring{};
}

void AddFoundTool(std::vector<Tool>& out, const std::wstring& exe) {
  if (exe.empty() || GetFileAttributesW(exe.c_str()) == INVALID_FILE_ATTRIBUTES) return;
  for (const auto& t : g.tools) {
    if (_wcsicmp(t.exe.c_str(), exe.c_str()) == 0) return;
  }
  for (const auto& t : out) {
    if (_wcsicmp(t.exe.c_str(), exe.c_str()) == 0) return;
  }
  Tool tl;
  tl.exe = exe;
  tl.name = FileDesc(exe);
  if (tl.name.empty()) tl.name = FileStem(exe);
  if (tl.name.empty()) return;
  tl.args = DefaultArgsFor(exe);
  out.push_back(tl);
}

void ScanVisualStudio(std::vector<Tool>& out, const std::wstring& root) {
  for (const wchar_t* year : {L"2022", L"2019", L"2017"}) {
    std::wstring base = JoinPath(root, std::wstring(L"Microsoft Visual Studio\\") + year);
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW(JoinPath(base, L"*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) continue;
    std::vector<std::wstring> editions;
    do {
      if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != L'.') {
        editions.push_back(fd.cFileName);
      }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    for (const auto& ed : editions) {
      AddFoundTool(out, JoinPath(base, ed + L"\\Common7\\IDE\\devenv.exe"));
    }
  }
}

std::vector<Tool> ScanInstalledTools() {
  std::vector<Tool> out;
  std::vector<std::wstring> roots;
  for (const wchar_t* var : {L"ProgramFiles", L"ProgramFiles(x86)", L"LOCALAPPDATA"}) {
    std::wstring r = EnvDir(var);
    if (!r.empty()) roots.push_back(r);
  }
  for (const auto& root : roots) {
    AddFoundTool(out, JoinPath(root, L"Microsoft VS Code\\Code.exe"));
    AddFoundTool(out, JoinPath(root, L"Huawei\\DevEco Studio\\bin\\devecostudio64.exe"));
    ScanVisualStudio(out, root);
  }
  return out;
}

void SaveAndRefresh() {
  Save();
  Rebuild();
  Relayout();
  InvalidateAll();
}

struct ToolModal {
  HWND hwnd = nullptr;
  bool alive = false;
  bool ok = false;
  Tool tool;
  HWND nameEd = nullptr;
  HWND exeEd = nullptr;
  HWND argEd = nullptr;
  HWND shortEd = nullptr;
  HWND prev = nullptr;
};

void UpdateToolPreview(ToolModal* st) {
  if (!st || !st->prev) return;
  std::wstring exe = Trim(GetWinText(st->exeEd));
  std::wstring args = Trim(GetWinText(st->argEd));
  std::wstring folder = Tr(StrSampleFolder);
  if (const Node* n = Find(g.sel); n && !n->folder.empty()) folder = n->folder;
  std::wstring cmd = std::wstring(Tr(StrPreview));
  cmd += exe.empty() ? std::wstring(Tr(StrToolNamePh)) : FileStem(exe) + L".exe";
  cmd += L"\n  ";
  cmd += ExpandArgs(args, folder);
  SetWindowTextW(st->prev, cmd.c_str());
}

LRESULT CALLBACK ToolProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  ToolModal* st = reinterpret_cast<ToolModal*>(GetWindowLongPtrW(h, GWLP_USERDATA));
  switch (m) {
    case WM_CREATE: {
      auto* cs = reinterpret_cast<CREATESTRUCTW*>(l);
      st = reinterpret_cast<ToolModal*>(cs->lpCreateParams);
      SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));
      st->hwnd = h;
      RECT c{};
      GetClientRect(h, &c);
      const int pad = S(16);
      const int lw = S(56);
      const int rh = S(26);
      const int bh = S(26);
      const int gap = S(6);
      const int bw = S(76);
      int y = pad;
      const int ew = c.right - pad * 2 - lw;
      const int exeW = Max(S(60), ew - (bw + gap) * 2);
      auto label = [&](const wchar_t* text) {
        HWND lb = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE | SS_LEFT, pad,
                                  y + S(5), lw, S(18), h, nullptr, g.inst, nullptr);
        SendMessageW(lb, WM_SETFONT, reinterpret_cast<WPARAM>(g.font), TRUE);
      };
      auto edit = [&](int id, const std::wstring& val, int width) {
        HWND e = CreateWindowExW(0, L"EDIT", val.c_str(),
                                 WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL | WS_BORDER,
                                 pad + lw, y, width, rh, h, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                 g.inst, nullptr);
        SendMessageW(e, WM_SETFONT, reinterpret_cast<WPARAM>(g.font), TRUE);
        ThemeControl(e);
        return e;
      };
      auto button = [&](int id, const wchar_t* text, int x) {
        HWND b = CreateWindowExW(0, L"BUTTON", text,
                                 WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, x, y - S(1), bw,
                                 bh, h, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g.inst, nullptr);
        SendMessageW(b, WM_SETFONT, reinterpret_cast<WPARAM>(g.font), TRUE);
        ThemeControl(b);
      };

      label(Tr(StrToolName));
      st->nameEd = edit(201, st->tool.name, ew);
      y += rh + S(10);

      label(Tr(StrToolExe));
      st->exeEd = edit(202, st->tool.exe, exeW);
      button(11, Tr(StrPickFolder), pad + lw + exeW + gap);
      button(12, Tr(StrPickExe), pad + lw + exeW + gap + bw + gap);
      y += rh + S(10);

      label(Tr(StrToolArgs));
      st->argEd = edit(203, st->tool.args, ew);
      y += rh + S(10);

      label(Tr(StrShortName));
      st->shortEd = edit(204, st->tool.shortName, ew);
      y += rh + S(6);

      HWND hint = CreateWindowExW(0, L"STATIC", Tr(StrToolHint), WS_CHILD | WS_VISIBLE | SS_LEFT,
                                  pad + lw, y, ew, RowH(), h, nullptr, g.inst, nullptr);
      SendMessageW(hint, WM_SETFONT, reinterpret_cast<WPARAM>(g.font), TRUE);
      y += S(40);

      st->prev = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_LEFT,
                                 pad, y, c.right - pad * 2, RowH(), h, nullptr, g.inst, nullptr);
      SendMessageW(st->prev, WM_SETFONT, reinterpret_cast<WPARAM>(g.font), TRUE);
      UpdateToolPreview(st);
      y += S(38);

      int by = c.bottom - bh - S(12);
      HWND ok = CreateWindowExW(0, L"BUTTON", Tr(StrOk),
                                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                                c.right - S(14) - bw, by, bw, bh, h,
                                reinterpret_cast<HMENU>(static_cast<INT_PTR>(1)), g.inst, nullptr);
      HWND cancel = CreateWindowExW(0, L"BUTTON", Tr(StrCancel),
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                                    c.right - S(14) - bw - S(8) - bw, by, bw, bh, h,
                                    reinterpret_cast<HMENU>(static_cast<INT_PTR>(2)), g.inst, nullptr);
      SendMessageW(ok, WM_SETFONT, reinterpret_cast<WPARAM>(g.font), TRUE);
      SendMessageW(cancel, WM_SETFONT, reinterpret_cast<WPARAM>(g.font), TRUE);
      ThemeControl(ok);
      ThemeControl(cancel);
      return 0;
    }
    case WM_COMMAND: {
      if (!st) break;
      int id = LOWORD(w);
      if (HIWORD(w) == EN_CHANGE) {
        if (id == 202 || id == 203) UpdateToolPreview(st);
        return 0;
      }
      if (id == 2) {
        st->alive = false;
        DestroyWindow(h);
        return 0;
      }
      if (id == 1) {
        std::wstring name = Trim(GetWinText(st->nameEd));
        std::wstring exe = Trim(GetWinText(st->exeEd));
        std::wstring args = Trim(GetWinText(st->argEd));
        if (name.empty()) {
          name = FileDesc(exe);
          if (name.empty()) name = FileStem(exe);
        }
        if (name.empty()) name = Tr(StrToolNamePh);
        for (auto& ch : name) {
          if (ch == L'|') ch = L'/';
        }
        st->tool.name = name;
        st->tool.exe = exe;
        st->tool.shortName = Trim(GetWinText(st->shortEd));
        st->tool.args = args.empty() ? std::wstring(L"{path}") : args;
        st->ok = true;
        st->alive = false;
        DestroyWindow(h);
        return 0;
      }
      if (id == 11) {
        std::wstring dir;
        if (PickFolderDlg(dir, h)) {
          std::wstring exe = DetectExe(dir);
          if (!exe.empty()) {
            SetWindowTextW(st->exeEd, exe.c_str());
            SyncArgsForExe(st->argEd, exe);
          }
          if (GetWindowTextLengthW(st->nameEd) == 0) {
            std::wstring nm = FileDesc(exe);
            if (nm.empty()) nm = FileStem(exe);
            if (nm.empty()) nm = FileStem(dir);
            SetWindowTextW(st->nameEd, nm.c_str());
          }
          UpdateToolPreview(st);
        }
        return 0;
      }
      if (id == 12) {
        wchar_t path[MAX_PATH]{};
        OPENFILENAMEW ofn{};
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = h;
        ofn.lpstrFilter = Tr(StrExeFilter);
        ofn.lpstrFile = path;
        ofn.nMaxFile = MAX_PATH;
        ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
        if (GetOpenFileNameW(&ofn)) {
          SetWindowTextW(st->exeEd, path);
          SyncArgsForExe(st->argEd, path);
          if (GetWindowTextLengthW(st->nameEd) == 0) {
            std::wstring nm = FileDesc(path);
            if (nm.empty()) nm = FileStem(path);
            SetWindowTextW(st->nameEd, nm.c_str());
          }
          UpdateToolPreview(st);
        }
        return 0;
      }
      return 0;
    }
    case WM_DRAWITEM: {
      auto* di = reinterpret_cast<DRAWITEMSTRUCT*>(l);
      if (!di) break;
      bool primary = di->CtlID == 1;
      bool pressed = (di->itemState & ODS_SELECTED) != 0;
      HBRUSH fill = primary ? g.brAccent : (pressed ? g.brHover : g.brWhite);
      HPEN pen = primary ? g.penNull : g.penLine;
      RoundFill(di->hDC, di->rcItem, fill, pen, S(8));
      wchar_t txt[64]{};
      GetWindowTextW(di->hwndItem, txt, 64);
      TextIn(di->hDC, di->rcItem, txt, primary ? kOnAccent : kText, DT_CENTER);
      return TRUE;
    }
    case WM_CLOSE:
      if (st) st->alive = false;
      DestroyWindow(h);
      return 0;
    case WM_ERASEBKGND: {
      RECT c{};
      GetClientRect(h, &c);
      FillRect(reinterpret_cast<HDC>(w), &c, g.brBg);
      return 1;
    }
    case WM_CTLCOLORSTATIC: {
      SetTextColor(reinterpret_cast<HDC>(w), kMuted);
      SetBkColor(reinterpret_cast<HDC>(w), kBg);
      return reinterpret_cast<LRESULT>(g.brBg);
    }
    case WM_CTLCOLOREDIT: {
      SetTextColor(reinterpret_cast<HDC>(w), kText);
      SetBkColor(reinterpret_cast<HDC>(w), kField);
      return reinterpret_cast<LRESULT>(g.brField);
    }
    default: break;
  }
  return DefWindowProcW(h, m, w, l);
}

bool EditToolModal(Tool& tool, bool isNew) {
  static bool registered = false;
  if (!registered) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = ToolProc;
    wc.hInstance = g.inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = g.brBg;
    wc.lpszClassName = L"WorkpinTool";
    RegisterClassW(&wc);
    registered = true;
  }
  ToolModal st;
  st.tool = tool;
  st.alive = true;
  EnableWindow(g.hwnd, FALSE);
  RECT pr{};
  GetWindowRect(g.hwnd, &pr);
  int w = S(620);
  int h = S(352);
  int x = pr.left + ((pr.right - pr.left) - w) / 2;
  int y = pr.top + ((pr.bottom - pr.top) - h) / 2;
  RECT wa{};
  if (SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0) && wa.right > wa.left) {
    if (x + w > wa.right) x = wa.right - w;
    if (y + h > wa.bottom) y = wa.bottom - h;
    if (x < wa.left) x = wa.left;
    if (y < wa.top) y = wa.top;
  }
  HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME, L"WorkpinTool",
                             isNew ? Tr(StrAddToolTitle) : Tr(StrEditToolTitle),
                             WS_POPUP | WS_CAPTION | WS_SYSMENU, x, y, w, h, g.hwnd, nullptr, g.inst,
                             &st);
  if (!dlg) {
    EnableWindow(g.hwnd, TRUE);
    return false;
  }
  ShowWindow(dlg, SW_SHOW);
  UpdateWindow(dlg);
  MSG msg{};
  while (st.alive && GetMessageW(&msg, nullptr, 0, 0)) {
    if (msg.message == WM_QUIT) {
      st.alive = false;
      PostQuitMessage(static_cast<int>(msg.wParam));
      break;
    }
    if (msg.message == WM_KEYDOWN && (msg.wParam == VK_ESCAPE || msg.wParam == VK_RETURN)) {
      int id = (msg.wParam == VK_RETURN) ? 1 : 2;
      if (st.alive) {
        SendMessageW(dlg, WM_COMMAND, MAKEWPARAM(id, BN_CLICKED), reinterpret_cast<LPARAM>(dlg));
      }
      continue;
    }
    if (!IsDialogMessageW(dlg, &msg)) {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
  }
  EnableWindow(g.hwnd, TRUE);
  SetForegroundWindow(g.hwnd);
  if (st.ok) tool = st.tool;
  return st.ok;
}

void AddToolFlow() {
  CommitDetail();
  Tool t;
  t.args = L"{path}";
  if (!EditToolModal(t, true)) return;
  t.name = UniqueToolName(t.name);
  g.tools.push_back(t);
  if (Node* n = Find(g.sel)) {
    n->tool = t.name;
    n->updated = NowMs();
  }
  SaveAndRefresh();
}

void EditToolFlow(int idx) {
  if (idx < 0 || idx >= static_cast<int>(g.tools.size())) return;
  CommitDetail();
  Tool t = g.tools[static_cast<size_t>(idx)];
  std::wstring oldName = t.name;
  if (!EditToolModal(t, false)) return;
  if (t.name.empty()) t.name = oldName;
  if (t.name != oldName) {
    t.name = UniqueToolName(t.name);
    for (auto& n : g.nodes) {
      if (n.tool == oldName) n.tool = t.name;
    }
  }
  g.tools[static_cast<size_t>(idx)] = t;
  SaveAndRefresh();
}

void DeleteToolFlow(int idx) {
  if (idx < 0 || idx >= static_cast<int>(g.tools.size())) return;
  CommitDetail();
  std::wstring name = g.tools[static_cast<size_t>(idx)].name;
  g.tools.erase(g.tools.begin() + idx);
  for (auto& n : g.nodes) {
    if (n.tool == name) n.tool.clear();
  }
  SaveAndRefresh();
}

void SetToolListStatus(HWND h, const wchar_t* text) {
  if (!h) return;
  auto* st = reinterpret_cast<ToolListModal*>(GetWindowLongPtrW(h, GWLP_USERDATA));
  if (!st) return;
  st->status = text ? text : L"";
  InvalidateRect(h, nullptr, FALSE);
  UpdateWindow(h);
}

struct ScanPickModal {
  HWND hwnd = nullptr;
  bool alive = false;
  bool ok = false;
  int added = 0;
  std::vector<Tool> items;
  std::vector<char> pick;
  int sel = -1;
  int hotRow = -1;
  int hotBtn = -1;
  bool tracking = false;
};

struct ScanPickGeom {
  RECT card{};
  RECT hint{};
  RECT row[64]{};
  int rowCount = 0;
  RECT btn[4]{};
};

int ScanPickPicked(const ScanPickModal* st) {
  int n = 0;
  for (char c : st->pick) {
    if (c) ++n;
  }
  return n;
}

ScanPickGeom ScanPickLayout(HWND h, const ScanPickModal* st) {
  ScanPickGeom gl{};
  RECT c{};
  GetClientRect(h, &c);
  const int pad = S(14);
  const int bh = S(30);
  const int gap = S(8);
  int by = c.bottom - pad - bh;
  int right = c.right - pad;
  gl.btn[3] = R(right - S(112), by, S(112), bh);
  gl.btn[2] = R(gl.btn[3].left - gap - S(80), by, S(80), bh);
  gl.btn[0] = R(pad, by, S(64), bh);
  gl.btn[1] = R(pad + S(64) + gap, by, S(76), bh);
  gl.card = R(pad, pad, Max(S(120), c.right - pad * 2), Max(S(80), by - S(12) - pad));
  gl.hint = R(gl.card.left + S(14), gl.card.top + S(10), gl.card.right - gl.card.left - S(28), S(18));
  int y = gl.hint.bottom + S(8);
  int n = static_cast<int>(st->items.size());
  if (n > 64) n = 64;
  for (int i = 0; i < n; ++i) {
    if (y + S(46) > gl.card.bottom - S(6)) {
      n = i;
      break;
    }
    gl.row[i] = R(gl.card.left + S(8), y, gl.card.right - gl.card.left - S(16), S(46));
    y += S(46);
  }
  gl.rowCount = n;
  return gl;
}

void ScanPickPaint(ScanPickModal* st, HDC dc) {
  RECT c{};
  GetClientRect(st->hwnd, &c);
  FillRect(dc, &c, g.brBg);
  SetBkMode(dc, TRANSPARENT);
  ScanPickGeom gm = ScanPickLayout(st->hwnd, st);
  const int rad = SkinRadius();
  RoundFill(dc, gm.card, g.brWhite, g.penLine, rad);

  wchar_t buf[160];
  const bool any = !st->items.empty();
  if (any) swprintf_s(buf, Tr(StrScanPickHint), static_cast<int>(st->items.size()));
  TextInF(dc, gm.hint, any ? buf : Tr(StrScanPickEmpty), kMuted, DT_LEFT | DT_END_ELLIPSIS,
          g.fontSmall);

  for (int i = 0; i < gm.rowCount; ++i) {
    const Tool& t = st->items[static_cast<size_t>(i)];
    bool sel = i == st->sel;
    RECT band = gm.row[i];
    band.left += S(2);
    band.right -= S(2);
    if (sel) {
      RoundFill(dc, band, g.brSel, g.penNull, Max(S(4), rad - S(4)));
    } else if (i == st->hotRow) {
      RoundFill(dc, band, g.brHover, g.penNull, Max(S(4), rad - S(4)));
    }
    int mid = (gm.row[i].top + gm.row[i].bottom) / 2;
    RECT cb = R(gm.row[i].left + S(10), mid - S(8), S(16), S(16));
    if (st->pick[static_cast<size_t>(i)]) {
      RoundFill(dc, cb, g.brAccent, g.penNull, S(4));
      TextInF(dc, cb, L"✓", kOnAccent, DT_CENTER, g.fontSmall);
    } else {
      RoundFill(dc, cb, g.brWhite, g.penLine, S(4));
    }
    std::wstring badge = ToolBadge(&t);
    int bwid = TextWF(dc, g.fontSmall, badge.c_str()) + S(16);
    int cx = cb.right + S(10);
    RECT chip{cx, mid - S(9), cx + bwid, mid + S(9)};
    COLORREF tc = ToolColor(&t);
    HBRUSH tb = CreateSolidBrush(tc);
    RoundFill(dc, chip, tb, g.penNull, S(5));
    DeleteObject(tb);
    int lum = (GetRValue(tc) * 299 + GetGValue(tc) * 587 + GetBValue(tc) * 114) / 1000;
    TextInF(dc, chip, badge.c_str(), lum > 150 ? RGB(0x11, 0x14, 0x18) : RGB(0xFF, 0xFF, 0xFF),
            DT_CENTER, g.fontSmall);

    RECT nm = gm.row[i];
    nm.left = chip.right + S(12);
    nm.right = gm.row[i].right - S(12);
    RECT nr = nm;
    nr.top = mid - S(17);
    nr.bottom = mid - S(1);
    TextIn(dc, nr, t.name.c_str(), kText, DT_LEFT | DT_END_ELLIPSIS);
    RECT er = nm;
    er.top = mid + S(1);
    er.bottom = mid + S(17);
    TextInF(dc, er, t.exe.c_str(), kMuted, DT_LEFT | DT_PATH_ELLIPSIS, g.fontMono);
  }

  const bool canAdd = ScanPickPicked(st) > 0;
  const wchar_t* labels[4] = {Tr(StrPickAll), Tr(StrPickNone), Tr(StrCancel), Tr(StrPickAdd)};
  for (int i = 0; i < 4; ++i) {
    bool primary = i == 3;
    bool usable = !primary || canAdd;
    bool hot = i == st->hotBtn && usable;
    HBRUSH fill = primary ? (canAdd ? g.brAccent : g.brField) : (hot ? g.brHover : g.brWhite);
    HPEN pen = primary ? (canAdd ? g.penNull : g.penLine) : (hot ? g.penAccent : g.penLine);
    RoundFill(dc, gm.btn[i], fill, pen, Max(S(6), rad - S(2)));
    COLORREF fg = primary ? (canAdd ? kOnAccent : kMuted) : (hot ? kAccent : kText);
    TextInF(dc, gm.btn[i], labels[i], fg, DT_CENTER, g.fontSmall);
  }
}

void ScanPickConfirm(ScanPickModal* st) {
  int n = 0;
  for (size_t i = 0; i < st->items.size(); ++i) {
    if (!st->pick[i]) continue;
    Tool t = st->items[i];
    t.name = UniqueToolName(t.name);
    g.tools.push_back(t);
    ++n;
  }
  st->added = n;
  st->ok = n > 0;
  if (n > 0) SaveAndRefresh();
  st->alive = false;
  DestroyWindow(st->hwnd);
}

LRESULT CALLBACK ScanPickProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  ScanPickModal* st = reinterpret_cast<ScanPickModal*>(GetWindowLongPtrW(h, GWLP_USERDATA));
  switch (m) {
    case WM_CREATE: {
      auto* cs = reinterpret_cast<CREATESTRUCTW*>(l);
      st = reinterpret_cast<ScanPickModal*>(cs->lpCreateParams);
      SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));
      st->hwnd = h;
      return 0;
    }
    case WM_PAINT: {
      PAINTSTRUCT ps{};
      HDC dc = BeginPaint(h, &ps);
      RECT c{};
      GetClientRect(h, &c);
      int w = Max(1, c.right);
      int hh = Max(1, c.bottom);
      static HDC mem = nullptr;
      static HBITMAP bmp = nullptr;
      static int mw = 0, mh = 0;
      if (!mem) mem = CreateCompatibleDC(dc);
      if (!bmp || mw != w || mh != hh) {
        if (bmp) DeleteObject(bmp);
        bmp = CreateCompatibleBitmap(dc, w, hh);
        mw = w;
        mh = hh;
      }
      HGDIOBJ old = SelectObject(mem, bmp);
      if (st) ScanPickPaint(st, mem);
      BitBlt(dc, 0, 0, w, hh, mem, 0, 0, SRCCOPY);
      SelectObject(mem, old);
      EndPaint(h, &ps);
      return 0;
    }
    case WM_ERASEBKGND:
      return 1;
    case WM_MOUSEMOVE: {
      if (!st) break;
      POINT pt{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
      ScanPickGeom gm = ScanPickLayout(h, st);
      int hr = -1;
      for (int i = 0; i < gm.rowCount; ++i) {
        if (PtInRect(&gm.row[i], pt)) hr = i;
      }
      int hb = -1;
      for (int i = 0; i < 4; ++i) {
        if (PtInRect(&gm.btn[i], pt)) hb = i;
      }
      if (hr != st->hotRow || hb != st->hotBtn) {
        st->hotRow = hr;
        st->hotBtn = hb;
        InvalidateRect(h, nullptr, FALSE);
      }
      if (!st->tracking) {
        TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, h, 0};
        TrackMouseEvent(&tme);
        st->tracking = true;
      }
      return 0;
    }
    case WM_MOUSELEAVE:
      if (st) {
        st->tracking = false;
        st->hotRow = -1;
        st->hotBtn = -1;
        InvalidateRect(h, nullptr, FALSE);
      }
      return 0;
    case WM_LBUTTONDOWN: {
      if (!st) break;
      POINT pt{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
      ScanPickGeom gm = ScanPickLayout(h, st);
      for (int i = 0; i < gm.rowCount; ++i) {
        if (!PtInRect(&gm.row[i], pt)) continue;
        st->sel = i;
        st->pick[static_cast<size_t>(i)] = st->pick[static_cast<size_t>(i)] ? 0 : 1;
        InvalidateRect(h, nullptr, FALSE);
        return 0;
      }
      for (int i = 0; i < 4; ++i) {
        if (!PtInRect(&gm.btn[i], pt)) continue;
        if (i == 2) {
          st->alive = false;
          DestroyWindow(h);
          return 0;
        }
        if (i == 3) {
          if (ScanPickPicked(st) > 0) {
            ScanPickConfirm(st);
            return 0;
          }
          return 0;
        }
        char v = i == 0 ? 1 : 0;
        for (auto& c2 : st->pick) c2 = v;
        InvalidateRect(h, nullptr, FALSE);
        return 0;
      }
      return 0;
    }
    case WM_KEYDOWN: {
      if (!st) break;
      int n = static_cast<int>(st->items.size());
      if (w == VK_DOWN && n > 0) {
        st->sel = Min(Max(st->sel, 0) + 1, n - 1);
        InvalidateRect(h, nullptr, FALSE);
        return 0;
      }
      if (w == VK_UP && n > 0) {
        st->sel = Max(0, Min(st->sel, n) - 1);
        InvalidateRect(h, nullptr, FALSE);
        return 0;
      }
      if (w == VK_SPACE && st->sel >= 0 && st->sel < n) {
        st->pick[static_cast<size_t>(st->sel)] = st->pick[static_cast<size_t>(st->sel)] ? 0 : 1;
        InvalidateRect(h, nullptr, FALSE);
        return 0;
      }
      if (w == VK_RETURN && ScanPickPicked(st) > 0) {
        ScanPickConfirm(st);
        return 0;
      }
      break;
    }
    case WM_CLOSE:
      if (st) st->alive = false;
      DestroyWindow(h);
      return 0;
    default: break;
  }
  return DefWindowProcW(h, m, w, l);
}

int ShowScanPicker(HWND owner, const std::vector<Tool>& found) {
  static bool registered = false;
  if (!registered) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = ScanPickProc;
    wc.hInstance = g.inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = g.brBg;
    wc.lpszClassName = L"WorkpinScanPick";
    RegisterClassW(&wc);
    registered = true;
  }
  ScanPickModal st;
  st.items = found;
  st.pick.assign(found.size(), 1);
  st.sel = found.empty() ? -1 : 0;
  st.alive = true;
  HWND parent = owner ? owner : g.hwnd;
  EnableWindow(parent, FALSE);
  RECT pr{};
  GetWindowRect(parent, &pr);
  int w = S(560);
  int hgt = S(400);
  int x = pr.left + ((pr.right - pr.left) - w) / 2;
  int y = pr.top + ((pr.bottom - pr.top) - hgt) / 2;
  RECT wa{};
  if (SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0) && wa.right > wa.left) {
    if (x + w > wa.right) x = wa.right - w;
    if (y + hgt > wa.bottom) y = wa.bottom - hgt;
    if (x < wa.left) x = wa.left;
    if (y < wa.top) y = wa.top;
  }
  HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME, L"WorkpinScanPick", Tr(StrScanPick),
                             WS_POPUP | WS_CAPTION | WS_SYSMENU, x, y, w, hgt, parent, nullptr, g.inst,
                             &st);
  if (!dlg) {
    EnableWindow(parent, TRUE);
    return -1;
  }
  ShowWindow(dlg, SW_SHOW);
  SetFocus(dlg);
  UpdateWindow(dlg);
  MSG msg{};
  while (st.alive && GetMessageW(&msg, nullptr, 0, 0)) {
    if (msg.message == WM_QUIT) {
      st.alive = false;
      PostQuitMessage(static_cast<int>(msg.wParam));
      break;
    }
    if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
      st.alive = false;
      DestroyWindow(dlg);
      continue;
    }
    if (!IsDialogMessageW(dlg, &msg)) {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
    if (!IsWindow(dlg)) break;
  }
  EnableWindow(parent, TRUE);
  SetForegroundWindow(parent);
  return st.ok ? st.added : -1;
}

void ScanToolsFlow(HWND host) {
  CommitDetail();
  if (host) SetToolListStatus(host, Tr(StrScanning));
  std::vector<Tool> found = ScanInstalledTools();
  int added = ShowScanPicker(host ? host : g.hwnd, found);
  if (!host) return;
  wchar_t buf[128];
  if (added > 0) {
    swprintf_s(buf, Tr(StrScanDone), added);
    SetToolListStatus(host, buf);
  } else if (found.empty()) {
    SetToolListStatus(host, Tr(StrScanNone));
  } else {
    SetToolListStatus(host, Tr(StrScanCancel));
  }
}

void ShowToolMenu() {
  CommitDetail();
  Node* sel = Find(g.sel);
  if (!sel) return;
  const std::wstring cur = sel->tool;
  HMENU m = CreatePopupMenu();
  AppendMenuW(m, MF_STRING | (cur.empty() ? MF_CHECKED : 0), 1, Tr(StrExplorer));
  for (int i = 0; i < static_cast<int>(g.tools.size()); ++i) {
    const Tool& tl = g.tools[static_cast<size_t>(i)];
    UINT f = MF_STRING;
    if (cur == tl.name) f |= MF_CHECKED;
    AppendMenuW(m, f, static_cast<UINT_PTR>(100 + i), tl.name.c_str());
  }
  AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(m, MF_STRING, 2, Tr(StrAddTool));
  if (!g.tools.empty()) {
    HMENU edit = CreatePopupMenu();
    HMENU del = CreatePopupMenu();
    for (int i = 0; i < static_cast<int>(g.tools.size()); ++i) {
      const wchar_t* nm = g.tools[static_cast<size_t>(i)].name.c_str();
      AppendMenuW(edit, MF_STRING, static_cast<UINT_PTR>(200 + i), nm);
      AppendMenuW(del, MF_STRING, static_cast<UINT_PTR>(300 + i), nm);
    }
    AppendMenuW(m, MF_POPUP, reinterpret_cast<UINT_PTR>(edit), Tr(StrEditTool));
    AppendMenuW(m, MF_POPUP, reinterpret_cast<UINT_PTR>(del), Tr(StrDeleteTool));
  }
  AppendMenuW(m, MF_STRING, 3, Tr(StrScanTools));
  POINT p{g.lay.toolBtn.left, g.lay.toolBtn.bottom};
  ClientToScreen(g.hwnd, &p);
  int cmd =
      TrackPopupMenu(m, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN, p.x, p.y, 0, g.hwnd, nullptr);
  DestroyMenu(m);
  if (cmd == 1) {
    if (Node* n = Find(g.sel); n && !n->tool.empty()) {
      n->tool.clear();
      n->updated = NowMs();
      SaveAndRefresh();
    }
    return;
  }
  if (cmd == 2) {
    AddToolFlow();
    return;
  }
  if (cmd == 3) {
    ScanToolsFlow(nullptr);
    return;
  }
  const int cnt = static_cast<int>(g.tools.size());
  if (cmd >= 100 && cmd < 100 + cnt) {
    if (Node* t = Find(g.sel)) {
      t->tool = g.tools[static_cast<size_t>(cmd - 100)].name;
      t->updated = NowMs();
      SaveAndRefresh();
    }
    return;
  }
  if (cmd >= 200 && cmd < 200 + cnt) {
    EditToolFlow(cmd - 200);
    return;
  }
  if (cmd >= 300 && cmd < 300 + cnt) {
    DeleteToolFlow(cmd - 300);
    return;
  }
}

void OnClick(Hit h, POINT pt) {
  switch (h.kind) {
    case HitKind::ScrollThumb:
      g.sbDrag = true;
      g.sbGrab = pt.y - ScrollThumbTop();
      SetCapture(g.hwnd);
      return;
    case HitKind::ScrollTrack: {
      int dir = (pt.y < ScrollThumbTop()) ? -1 : 1;
      g.scrollY += dir * Max(RowH(), TreeViewH() * 4 / 5);
      ClampScroll();
      InvalidateAll();
      return;
    }
    case HitKind::BodyThumb:
      g.bodySbDrag = true;
      g.bodySbGrab = pt.y - BodyThumbTop();
      SetCapture(g.hwnd);
      return;
    case HitKind::BodyTrack: {
      int dir = (pt.y < BodyThumbTop()) ? -1 : 1;
      BodyScrollBy(dir * Max(1, BodyVisibleLines() - 1));
      return;
    }
    case HitKind::BodyLock:
      SetBodyLocked(!g.bodyLocked);
      return;
    case HitKind::MoreBtn: ShowMoreMenu(); return;
    case HitKind::FilterBtn: ShowFilterMenu(); return;
    case HitKind::Empty:
    case HitKind::NewTheme: AddNode(0, Kind::Theme); return;
    case HitKind::Folder: {
      if (Node* n = Find(h.id)) OpenNodeFolder(n);
      return;
    }
    case HitKind::FolderBtn: {
      CommitDetail();
      Node* n = Find(g.sel);
      if (!n) return;
      if (n->folder.empty()) PickFolderInto();
      else OpenNodeFolder(n);
      return;
    }
    case HitKind::ToolBtn: ShowToolMenu(); return;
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
  if (h == g.bodyEd &&
      (m == WM_KEYDOWN || m == WM_KEYUP || m == WM_CHAR || m == WM_MOUSEWHEEL ||
       m == WM_VSCROLL || m == WM_HSCROLL || m == WM_LBUTTONUP || m == WM_PASTE ||
       m == WM_CUT || m == WM_UNDO)) {
    LRESULT r = DefSubclassProc(h, m, w, l);
    if (g.hwnd) InvalidateRect(g.hwnd, nullptr, FALSE);
    return r;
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

// 窗口跑到屏幕外或尺寸异常时拉回工作区中央，避免「程序没在运行」的误会
void BringBackOnScreen(HWND h) {
  if (!h) return;
  RECT r{};
  if (!GetWindowRect(h, &r)) return;
  int w = r.right - r.left;
  int hh = r.bottom - r.top;
  RECT wa{};
  if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0)) return;
  bool bad = w < 200 || hh < 200 || r.left <= -30000 || r.top <= -30000 ||
             r.right <= wa.left || r.bottom <= wa.top || r.left >= wa.right || r.top >= wa.bottom;
  if (bad) {
    int nw = w < 200 ? S(357) : w;
    int nh = hh < 200 ? (wa.bottom - wa.top - S(80)) : hh;
    SetWindowPos(h, HWND_TOP, wa.left + (wa.right - wa.left - nw) / 2,
                 wa.top + S(20), nw, nh, SWP_SHOWWINDOW);
    return;
  }
  if (r.left < wa.left) SetWindowPos(h, nullptr, wa.left, r.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
  if (r.top < wa.top) SetWindowPos(h, nullptr, r.left, wa.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
}

void ShowMain() {
  if (!g.hwnd) return;
  if (IsIconic(g.hwnd)) ShowWindow(g.hwnd, SW_RESTORE);
  ShowWindow(g.hwnd, SW_SHOW);
  BringBackOnScreen(g.hwnd);
  SetForegroundWindow(g.hwnd);
}

void ToggleStartup() {
  g.startup = !g.startup;
  ApplyStartup();
  Save();
}

const wchar_t* SkinName(int i) {
  if (i < 0 || i >= kSkinCount) return L"";
  return g.lang == Lang::En ? kSkins[i].nameEn : kSkins[i].nameZh;
}

void ApplyWindowChrome() {
  if (!g.hwnd) return;
  static HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
  if (!dwm) return;
  using SetAttrFn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
  static SetAttrFn setAttr = reinterpret_cast<SetAttrFn>(GetProcAddress(dwm, "DwmSetWindowAttribute"));
  if (!setAttr) return;
  constexpr DWORD kCorner = 33;  // DWMWA_WINDOW_CORNER_PREFERENCE
  constexpr DWORD kCaption = 20; // DWMWA_USE_IMMERSIVE_DARK_MODE
  constexpr DWORD kBorder = 34;  // DWMWA_BORDER_COLOR
  int round = 2;                 // DWMWCP_ROUND
  setAttr(g.hwnd, kCorner, &round, sizeof(round));
  BOOL dark = g.dark ? TRUE : FALSE;
  setAttr(g.hwnd, kCaption, &dark, sizeof(dark));
  COLORREF border = kLine;
  setAttr(g.hwnd, kBorder, &border, sizeof(border));
  SetWindowPos(g.hwnd, nullptr, 0, 0, 0, 0,
               SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

void SkinNativeControls()
{
  const wchar_t* theme = g.dark ? L"DarkMode_Explorer" : L"";
  for (HWND h : {g.search, g.titleEd, g.folderEd, g.bodyEd}) {
    if (!h) continue;
    SetWindowTheme(h, theme, theme);
    InvalidateRect(h, nullptr, TRUE);
  }
}

void SetSkin(int skin) {
  if (skin == g.skin) return;
  g.skin = skin;
  ApplyPalette();
  CreateBrushes();
  SkinNativeControls();
  ApplyWindowChrome();
  Save();
  Relayout();
  InvalidateAll();
}

void SetFontPick(int pick) {
  if (pick == g.fontPick) return;
  g.fontPick = pick;
  CreateFontForDpi();
  Save();
  Relayout();
  for (HWND h : {g.search, g.titleEd, g.folderEd, g.bodyEd}) {
    if (h) InvalidateRect(h, nullptr, TRUE);
  }
  InvalidateAll();
}

void ShowTrayMenu() {
  HMENU m = CreatePopupMenu();
  AppendMenuW(m, MF_STRING, 1, Tr(StrShow));
  AppendMenuW(m, MF_STRING | (g.startup ? MF_CHECKED : 0), 2, Tr(StrStartup));
  HMENU skins = CreatePopupMenu();
  AppendMenuW(skins, MF_STRING | (g.skin < 0 ? MF_CHECKED : 0), 10, Tr(StrThemeAuto));
  for (int i = 0; i < kSkinCount; ++i) {
    AppendMenuW(skins, MF_STRING | (g.skin == i ? MF_CHECKED : 0), static_cast<UINT_PTR>(11 + i),
                SkinName(i));
  }
  AppendMenuW(m, MF_POPUP, reinterpret_cast<UINT_PTR>(skins), Tr(StrTheme));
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
  else if (cmd == 10) SetSkin(-1);
  else if (cmd >= 11 && cmd < 11 + kSkinCount) SetSkin(cmd - 11);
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
      ApplyPalette();
      CreateFontForDpi();
      CreateBrushes();
      ApplyWindowChrome();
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
                                 WS_CHILD | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_TABSTOP,
                                 0, 0, 10, 10, hwnd, reinterpret_cast<HMENU>(102), g.inst, nullptr);
      for (HWND h : {g.search, g.titleEd, g.folderEd, g.bodyEd}) {
        SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(g.font), TRUE);
        SetWindowTheme(h, L"", L"");
        SetWindowSubclass(h, SubEdit, 1, 0);
        SendMessageW(h, EM_SETLIMITTEXT, 100000, 0);
      }
      SendMessageW(g.bodyEd, EM_SETREADONLY, TRUE, 0);
      SendMessageW(g.titleEd, WM_SETFONT, reinterpret_cast<WPARAM>(g.fontTitle), TRUE);
      SkinNativeControls();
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
      if (lParam && wcscmp(reinterpret_cast<const wchar_t*>(lParam), L"ImmersiveColorSet") == 0) {
        if (g.skin < 0) {
          ApplyPalette();
          CreateBrushes();
          SkinNativeControls();
          ApplyWindowChrome();
        }
        Relayout();
        InvalidateAll();
        return 0;
      }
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
      SetBkColor(reinterpret_cast<HDC>(wParam), kField);
      return reinterpret_cast<LRESULT>(g.brField);
    }
    case WM_CTLCOLORSTATIC: {
      if (reinterpret_cast<HWND>(lParam) == g.bodyEd) {
        SetTextColor(reinterpret_cast<HDC>(wParam), kText);
        SetBkColor(reinterpret_cast<HDC>(wParam), kField);
        return reinterpret_cast<LRESULT>(g.brField);
      }
      break;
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
      } else if (HIWORD(wParam) == EN_CHANGE && from == g.bodyEd && !g.suppress) {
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
        if (h.kind == HitKind::NewTheme || h.kind == HitKind::MoreBtn ||
            h.kind == HitKind::FilterBtn || h.kind == HitKind::Empty || h.kind == HitKind::Add ||
            h.kind == HitKind::Rename || h.kind == HitKind::Status ||
            h.kind == HitKind::Folder || h.kind == HitKind::FolderBtn ||
            h.kind == HitKind::ToolBtn || h.kind == HitKind::BodyLock ||
            h.kind == HitKind::BodyThumb || h.kind == HitKind::BodyTrack ||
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
      if (g.sbDrag) {
        ScrollToThumbY(pt.y);
        return 0;
      }
      if (g.bodySbDrag) {
        BodyScrollToY(pt.y);
        return 0;
      }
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
      if (g.bodySbDrag) {
        g.bodySbDrag = false;
        if (GetCapture() == hwnd) ReleaseCapture();
        InvalidateAll();
        return 0;
      }
      if (g.sbDrag) {
        g.sbDrag = false;
        if (GetCapture() == hwnd) ReleaseCapture();
        InvalidateAll();
        return 0;
      }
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
          h.kind == HitKind::Folder) {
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
        g.scrollY -= (delta / WHEEL_DELTA) * RowH() * 3;
        ClampScroll();
        PlaceRename();
        InvalidateAll();
        return 0;
      }
      if (g.sel && Find(g.sel) && PtInRect(&g.lay.bodyEd, pt)) {
        BodyScrollBy(-(GET_WHEEL_DELTA_WPARAM(wParam) / WHEEL_DELTA) * 3);
        return 0;
      }
      break;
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
                        g.brDoing, g.brPaused, g.brDone, g.brChange, g.brAccent, g.brField,
                        g.brScroll, g.brOnAccent}) {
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
      BringBackOnScreen(existing);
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
