// 五子棋 - Windows 原生 GDI 版本
// 编译: cl /EHsc /std:c++17 gomoku.cpp /link user32.lib gdi32.lib
//   或: g++ -std=c++17 gomoku.cpp -lgdi32 -o gomoku.exe -mwindows -municode

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>
#include <windowsx.h>
#include <cmath>
#include <string>
#include <vector>
#include <sstream>

constexpr int BOARD_SIZE      = 15;
constexpr int CELL_SIZE       = 36;
constexpr int PADDING         = 30;
constexpr int STONE_RADIUS    = 15;
constexpr int BOARD_PX        = CELL_SIZE * (BOARD_SIZE - 1) + PADDING * 2;
constexpr int HEADER_HEIGHT   = 56;
constexpr int STATUS_HEIGHT   = 46;
constexpr int BUTTON_HEIGHT   = 44;
constexpr int MARGIN          = 20;

constexpr int WIN_W = BOARD_PX + MARGIN * 2;
constexpr int WIN_H = HEADER_HEIGHT + STATUS_HEIGHT + BOARD_PX + BUTTON_HEIGHT + MARGIN * 4;

// 按钮区域
constexpr int BTN_RESTART_X = MARGIN;
constexpr int BTN_RESTART_Y = HEADER_HEIGHT + STATUS_HEIGHT + BOARD_PX + MARGIN * 3;
constexpr int BTN_RESTART_W = 148;
constexpr int BTN_RESTART_H = BUTTON_HEIGHT;

constexpr int BTN_UNDO_X = MARGIN + BTN_RESTART_W + 12;
constexpr int BTN_UNDO_Y = BTN_RESTART_Y;
constexpr int BTN_UNDO_W = 90;
constexpr int BTN_UNDO_H = BUTTON_HEIGHT;

// 棋盘在窗口中的偏移
constexpr int BOARD_LEFT = MARGIN;
constexpr int BOARD_TOP  = HEADER_HEIGHT + STATUS_HEIGHT + MARGIN;

// 颜色定义
constexpr COLORREF CLR_BG          = RGB(26,  26,  46);
constexpr COLORREF CLR_PANEL       = RGB(22,  33,  62);
constexpr COLORREF CLR_TEXT        = RGB(224, 224, 224);
constexpr COLORREF CLR_ACCENT      = RGB(232, 184, 109);
constexpr COLORREF CLR_BOARD       = RGB(212, 160, 87);
constexpr COLORREF CLR_BOARD_LINE  = RGB(93,  58,  26);
constexpr COLORREF CLR_BLACK       = RGB(34,  34,  34);
constexpr COLORREF CLR_WHITE       = RGB(245, 245, 245);
constexpr COLORREF CLR_HIGHLIGHT   = RGB(255, 68,  68);
constexpr COLORREF CLR_OVERLAY     = RGB(0,   0,   0);
constexpr COLORREF CLR_ACTIVE_BG   = RGB(232, 184, 109);
constexpr COLORREF CLR_DIM         = RGB(120, 120, 130);

enum class Stone { None = 0, Black, White };
enum class Player { Black, White };

struct Move { int row; int col; Stone stone; };

class GomokuGame {
public:
    GomokuGame() { Init(); }

    void Init() {
        grid_.assign(BOARD_SIZE, std::vector<Stone>(BOARD_SIZE, Stone::None));
        current_  = Player::Black;
        over_     = false;
        history_.clear();
        hover_    = { -1, -1 };
    }

    bool IsOver()         const { return over_; }
    Stone CurrentStone()  const { return current_ == Player::Black ? Stone::Black : Stone::White; }
    Stone At(int r, int c) const { return r >= 0 && r < BOARD_SIZE && c >= 0 && c < BOARD_SIZE ? grid_[r][c] : Stone::None; }
    const auto& History() const { return history_; }
    int  MoveCount()      const { return (int)history_.size(); }

    bool Place(int row, int col) {
        if (over_ || row < 0 || row >= BOARD_SIZE || col < 0 || col >= BOARD_SIZE) return false;
        if (grid_[row][col] != Stone::None) return false;
        Stone s = CurrentStone();
        grid_[row][col] = s;
        history_.push_back({ row, col, s });
        if (CheckWin(row, col, s)) {
            over_ = true;
            winner_ = s;
            return true;
        }
        if ((int)history_.size() == BOARD_SIZE * BOARD_SIZE) {
            over_ = true;
            winner_ = Stone::None; // draw
            return true;
        }
        current_ = (current_ == Player::Black) ? Player::White : Player::Black;
        return true;
    }

    bool Undo() {
        if (over_ || history_.empty()) return false;
        auto m = history_.back(); history_.pop_back();
        grid_[m.row][m.col] = Stone::None;
        current_ = (m.stone == Stone::Black) ? Player::Black : Player::White;
        return true;
    }

    void SetHover(int row, int col) { hover_ = { row, col }; }
    int  HoverRow() const { return hover_.first; }
    int  HoverCol() const { return hover_.second; }
    Stone Winner() const { return winner_; }

private:
    bool CheckWin(int row, int col, Stone s) {
        const int dirs[4][2] = {{0,1},{1,0},{1,1},{1,-1}};
        for (auto& d : dirs) {
            int cnt = 1;
            for (int i = 1; i < 5; ++i) {
                int r = row + d[0] * i, c = col + d[1] * i;
                if (r >= 0 && r < BOARD_SIZE && c >= 0 && c < BOARD_SIZE && grid_[r][c] == s) cnt++; else break;
            }
            for (int i = 1; i < 5; ++i) {
                int r = row - d[0] * i, c = col - d[1] * i;
                if (r >= 0 && r < BOARD_SIZE && c >= 0 && c < BOARD_SIZE && grid_[r][c] == s) cnt++; else break;
            }
            if (cnt >= 5) return true;
        }
        return false;
    }

    std::vector<std::vector<Stone>> grid_;
    std::vector<Move> history_;
    Player      current_{Player::Black};
    bool        over_{false};
    Stone       winner_{Stone::None};
    std::pair<int,int> hover_{-1, -1};
};

// ===================== 全局状态 =====================
GomokuGame gGame;
HWND      gHwndRestart = nullptr;
HWND      gHwndUndo    = nullptr;
HFONT     gFontHeader  = nullptr;
HFONT     gFontStatus  = nullptr;
HFONT     gFontBtn     = nullptr;
HFONT     gFontLabel   = nullptr;

// ===================== 绘图辅助 =====================
RECT BoardRect() {
    return { BOARD_LEFT, BOARD_TOP, BOARD_LEFT + BOARD_PX, BOARD_TOP + BOARD_PX };
}

void DrawStone(HDC hdc, int x, int y, Stone s) {
    HBRUSH br;
    HPEN pen;
    if (s == Stone::Black) {
        br  = CreateSolidBrush(CLR_BLACK);
        pen = CreatePen(PS_SOLID, 1, RGB(40,40,40));
    } else {
        br  = CreateSolidBrush(CLR_WHITE);
        pen = CreatePen(PS_SOLID, 1, RGB(180,180,180));
    }
    SelectObject(hdc, br);
    SelectObject(hdc, pen);
    Ellipse(hdc, x - STONE_RADIUS, y - STONE_RADIUS, x + STONE_RADIUS, y + STONE_RADIUS);
    DeleteObject(pen);
    DeleteObject(br);

    // 高光
    if (s == Stone::Black) {
        HPEN hp2 = CreatePen(PS_SOLID, 1, RGB(90,90,90));
        SelectObject(hdc, hp2);
        int hl = STONE_RADIUS / 2;
        Arc(hdc, x - hl, y - hl, x + hl, y + hl, x - hl, y, x + hl, y - hl);
        DeleteObject(hp2);
    }
}

std::pair<int,int> ScreenToBoard(int sx, int sy) {
    int brx = BOARD_LEFT + PADDING;
    int bry = BOARD_TOP  + PADDING;
    int col = (int)round((double)(sx - brx) / CELL_SIZE);
    int row = (int)round((double)(sy - bry) / CELL_SIZE);
    int cx  = brx + col * CELL_SIZE;
    int cy  = bry + row * CELL_SIZE;
    if (abs(sx - cx) > STONE_RADIUS || abs(sy - cy) > STONE_RADIUS) return {-1, -1};
    if (row < 0 || row >= BOARD_SIZE || col < 0 || col >= BOARD_SIZE) return {-1, -1};
    return {row, col};
}

void DrawBoard(HDC hdc) {
    RECT rc = BoardRect();

    // 棋盘背景
    HBRUSH brBoard = CreateSolidBrush(CLR_BOARD);
    HPEN   penFrame = CreatePen(PS_SOLID, 0, CLR_BOARD);
    SelectObject(hdc, brBoard);
    SelectObject(hdc, penFrame);
    RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, 10, 10);
    DeleteObject(penFrame);
    DeleteObject(brBoard);

    // 木纹（细微横线）
    HPEN penTexture = CreatePen(PS_SOLID, 1, RGB(180, 140, 90));
    SelectObject(hdc, penTexture);
    for (int i = 0; i < BOARD_SIZE; i++) {
        int y = BOARD_TOP + PADDING + i * CELL_SIZE;
        MoveToEx(hdc, BOARD_LEFT + PADDING, y, nullptr);
        LineTo(hdc, BOARD_LEFT + PADDING + (BOARD_SIZE - 1) * CELL_SIZE, y);
    }
    DeleteObject(penTexture);

    // 网格线
    HPEN penGrid = CreatePen(PS_SOLID, 1, CLR_BOARD_LINE);
    SelectObject(hdc, penGrid);
    for (int i = 0; i < BOARD_SIZE; i++) {
        int pos = BOARD_LEFT + PADDING + i * CELL_SIZE;
        MoveToEx(hdc, BOARD_LEFT + PADDING, BOARD_TOP + PADDING + i * CELL_SIZE, nullptr);
        LineTo(hdc, BOARD_LEFT + PADDING + (BOARD_SIZE - 1) * CELL_SIZE, BOARD_TOP + PADDING + i * CELL_SIZE);
        MoveToEx(hdc, pos, BOARD_TOP + PADDING, nullptr);
        LineTo(hdc, pos, BOARD_TOP + PADDING + (BOARD_SIZE - 1) * CELL_SIZE);
    }
    DeleteObject(penGrid);

    // 星位
    HBRUSH brStar = CreateSolidBrush(CLR_BOARD_LINE);
    SelectObject(hdc, brStar);
    int sp[9][2] = {{3,3},{3,7},{3,11},{7,3},{7,7},{7,11},{11,3},{11,7},{11,11}};
    for (auto& p : sp) {
        int cx = BOARD_LEFT + PADDING + p[1] * CELL_SIZE;
        int cy = BOARD_TOP  + PADDING + p[0] * CELL_SIZE;
        Ellipse(hdc, cx - 3, cy - 3, cx + 4, cy + 4);
    }
    DeleteObject(brStar);

    // 棋子
    for (int r = 0; r < BOARD_SIZE; r++) {
        for (int c = 0; c < BOARD_SIZE; c++) {
            Stone s = gGame.At(r, c);
            if (s != Stone::None) {
                int cx = BOARD_LEFT + PADDING + c * CELL_SIZE;
                int cy = BOARD_TOP  + PADDING + r * CELL_SIZE;
                DrawStone(hdc, cx, cy, s);
            }
        }
    }

    // 最后一手高亮
    const auto& hist = gGame.History();
    if (!hist.empty()) {
        auto last = hist.back();
        int lx = BOARD_LEFT + PADDING + last.col * CELL_SIZE;
        int ly = BOARD_TOP  + PADDING + last.row * CELL_SIZE;
        HPEN penHL = CreatePen(PS_SOLID, 2, CLR_HIGHLIGHT);
        HBRUSH brNull = (HBRUSH)GetStockObject(NULL_BRUSH);
        SelectObject(hdc, brNull);
        SelectObject(hdc, penHL);
        Ellipse(hdc, lx - STONE_RADIUS - 2, ly - STONE_RADIUS - 2,
                     lx + STONE_RADIUS + 2, ly + STONE_RADIUS + 2);
        DeleteObject(penHL);
    }

    // 悬停预览
    if (!gGame.IsOver()) {
        int hr = gGame.HoverRow(), hc = gGame.HoverCol();
        if (hr >= 0 && hc >= 0 && gGame.At(hr, hc) == Stone::None) {
            int hx = BOARD_LEFT + PADDING + hc * CELL_SIZE;
            int hy = BOARD_TOP  + PADDING + hr * CELL_SIZE;
            // 半透明效果用 XOR
            HBRUSH brHover;
            if (gGame.CurrentStone() == Stone::Black)
                brHover = CreateSolidBrush(RGB(80,80,80));
            else
                brHover = CreateSolidBrush(RGB(220,220,220));
            SelectObject(hdc, brHover);
            HPEN penH = CreatePen(PS_SOLID, 1, RGB(150,150,150));
            SelectObject(hdc, penH);
            Ellipse(hdc, hx - STONE_RADIUS, hy - STONE_RADIUS, hx + STONE_RADIUS, hy + STONE_RADIUS);
            DeleteObject(penH);
            DeleteObject(brHover);
        }
    }

    // 行列标签
    SelectObject(hdc, gFontLabel);
    SetTextColor(hdc, CLR_BOARD_LINE);
    SetBkMode(hdc, TRANSPARENT);
    const wchar_t* letters = L"ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    for (int i = 0; i < BOARD_SIZE; i++) {
        wchar_t buf[2] = { letters[i], 0 };
        int tx = BOARD_LEFT + PADDING + i * CELL_SIZE;
        int ty = BOARD_TOP + PADDING - 18;
        RECT lr = { tx - 10, ty - 6, tx + 10, ty + 8 };
        DrawTextW(hdc, buf, 1, &lr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        wchar_t nbuf[4];
        swprintf_s(nbuf, L"%d", i + 1);
        RECT nr = { BOARD_LEFT + PADDING - 20, BOARD_TOP + PADDING + i * CELL_SIZE - 8,
                    BOARD_LEFT + PADDING - 5,  BOARD_TOP + PADDING + i * CELL_SIZE + 8 };
        DrawTextW(hdc, nbuf, -1, &nr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }
}

void DrawHeader(HDC hdc) {
    SelectObject(hdc, gFontHeader);
    SetTextColor(hdc, CLR_ACCENT);
    SetBkMode(hdc, TRANSPARENT);
    RECT r = { 0, 0, WIN_W, HEADER_HEIGHT };
    DrawTextW(hdc, L"五 子 棋", -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void DrawStatus(HDC hdc) {
    SelectObject(hdc, gFontStatus);
    SetBkMode(hdc, TRANSPARENT);

    int y = HEADER_HEIGHT;
    int h = STATUS_HEIGHT;

    // 黑方指示器
    bool blackActive = !gGame.IsOver() && gGame.CurrentStone() == Stone::Black;
    {
        HBRUSH brBg = CreateSolidBrush(blackActive ? RGB(55,50,35) : RGB(30,30,45));
        HPEN   penB = CreatePen(PS_SOLID, blackActive ? 2 : 1, blackActive ? CLR_ACTIVE_BG : RGB(60,60,70));
        SelectObject(hdc, brBg); SelectObject(hdc, penB);
        RoundRect(hdc, 110, y + 9, 195, y + h - 9, 8, 8);
        DeleteObject(penB); DeleteObject(brBg);

        HBRUSH brS = CreateSolidBrush(CLR_BLACK);
        HPEN penS = CreatePen(PS_SOLID, 1, RGB(40, 40, 40));
        SelectObject(hdc, brS); SelectObject(hdc, penS);
        Ellipse(hdc, 122, y + 14, 142, y + h - 14);
        DeleteObject(penS); DeleteObject(brS);

        SetTextColor(hdc, blackActive ? CLR_ACTIVE_BG : CLR_DIM);
        RECT tr = { 148, y, 195, y + h };
        DrawTextW(hdc, L"黑方", -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    // VS
    SetTextColor(hdc, RGB(80, 80, 90));
    RECT vsr = { 195, y, 240, y + h };
    DrawTextW(hdc, L"VS", -1, &vsr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    // 白方指示器
    bool whiteActive = !gGame.IsOver() && gGame.CurrentStone() == Stone::White;
    {
        HBRUSH brBg = CreateSolidBrush(whiteActive ? RGB(55,50,35) : RGB(30,30,45));
        HPEN   penB = CreatePen(PS_SOLID, whiteActive ? 2 : 1, whiteActive ? CLR_ACTIVE_BG : RGB(60,60,70));
        SelectObject(hdc, brBg); SelectObject(hdc, penB);
        RoundRect(hdc, 240, y + 9, 325, y + h - 9, 8, 8);
        DeleteObject(penB); DeleteObject(brBg);

        HBRUSH brS = CreateSolidBrush(CLR_WHITE);
        HPEN penS = CreatePen(PS_SOLID, 1, RGB(180, 180, 180));
        SelectObject(hdc, brS); SelectObject(hdc, penS);
        Ellipse(hdc, 252, y + 14, 272, y + h - 14);
        DeleteObject(penS); DeleteObject(brS);

        SetTextColor(hdc, whiteActive ? CLR_ACTIVE_BG : CLR_DIM);
        RECT tr = { 278, y, 325, y + h };
        DrawTextW(hdc, L"白方", -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    // 手数
    {
        SetTextColor(hdc, CLR_DIM);
        SelectObject(hdc, gFontLabel);
        wchar_t buf[32];
        if (gGame.IsOver())
            wcscpy_s(buf, L"已结束");
        else
            swprintf_s(buf, L"第 %d 手", gGame.MoveCount() + 1);
        RECT mr = { 340, y, 440, y + h };
        DrawTextW(hdc, buf, -1, &mr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }
}

void DrawOverlay(HDC hdc) {
    if (!gGame.IsOver()) return;

    RECT rc = BoardRect();
    // 半透明遮罩（深色叠加层）
    HBRUSH brOv = CreateSolidBrush(RGB(0, 0, 0));
    SelectObject(hdc, brOv);
    RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, 10, 10);
    DeleteObject(brOv);

    // 获胜文字
    SelectObject(hdc, gFontStatus);
    SetBkMode(hdc, TRANSPARENT);

    const wchar_t* msg;
    COLORREF clr;
    Stone w = gGame.Winner();
    if (w == Stone::Black) { msg = L"黑方胜！"; clr = CLR_BLACK; }
    else if (w == Stone::White) { msg = L"白方胜！"; clr = CLR_WHITE; }
    else { msg = L"平局"; clr = CLR_ACCENT; }

    SetTextColor(hdc, clr);
    RECT tr = rc;
    tr.top += rc.bottom / 2 - rc.top - 25;
    DrawTextW(hdc, msg, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

// ===================== 按钮创建 =====================
HWND CreateStyledButton(HINSTANCE hInst, HWND parent, const wchar_t* text,
                         int x, int y, int w, int h, int id) {
    HWND btn = CreateWindowW(L"BUTTON", text,
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_CENTER | BS_VCENTER,
        x, y, w, h, parent, (HMENU)(INT_PTR)id, hInst, nullptr);
    SendMessageW(btn, WM_SETFONT, (WPARAM)gFontBtn, TRUE);
    return btn;
}

// ===================== 窗口过程 =====================
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        HINSTANCE hi = ((LPCREATESTRUCT)lp)->hInstance;

        // 创建字体
        gFontHeader = CreateFontW(32, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            DEFAULT_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei");
        gFontStatus = CreateFontW(17, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            DEFAULT_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei");
        gFontBtn    = CreateFontW(16, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            DEFAULT_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei");
        gFontLabel  = CreateFontW(11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            DEFAULT_QUALITY, DEFAULT_PITCH, L"Consolas");

        gHwndUndo    = CreateStyledButton(hi, hwnd, L"\u27F2 悔棋",
                          BTN_UNDO_X, BTN_UNDO_Y, BTN_UNDO_W, BTN_UNDO_H, 102);
        gHwndRestart = CreateStyledButton(hi, hwnd, L"\U0001F504 新的一局",
                          BTN_RESTART_X, BTN_RESTART_Y, BTN_RESTART_W, BTN_RESTART_H, 101);
        return 0;
    }

    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == 101) {
            // 新的一局
            gGame.Init();
            InvalidateRect(hwnd, nullptr, TRUE);
        } else if (id == 102) {
            // 悔棋
            if (gGame.Undo())
                InvalidateRect(hwnd, nullptr, TRUE);
        }
        return 0;
    }

    case WM_LBUTTONDOWN: {
        int mx = GET_X_LPARAM(lp);
        int my = GET_Y_LPARAM(lp);
        auto [row, col] = ScreenToBoard(mx, my);
        if (row >= 0 && col >= 0) {
            if (!gGame.IsOver() && gGame.At(row, col) == Stone::None) {
                gGame.Place(row, col);
                InvalidateRect(hwnd, nullptr, TRUE);
                if (gGame.IsOver()) {
                    const wchar_t* title = L"五子棋";
                    const wchar_t* msg;
                    if (gGame.Winner() == Stone::Black)      msg = L"黑方获胜！\n\n点击「新的一局」开始下一盘。";
                    else if (gGame.Winner() == Stone::White) msg = L"白方获胜！\n\n点击「新的一局」开始下一盘。";
                    else                                     msg = L"平局！\n\n点击「新的一局」开始下一盘。";
                    MessageBoxW(hwnd, msg, title, MB_OK | MB_ICONINFORMATION);
                }
            }
        }
        return 0;
    }

    case WM_MOUSEMOVE: {
        int mx = GET_X_LPARAM(lp);
        int my = GET_Y_LPARAM(lp);
        POINT pt = { mx, my };

        // 只在棋盘区域更新 hover
        RECT br = BoardRect();
        if (PtInRect(&br, pt) && !gGame.IsOver()) {
            auto [row, col] = ScreenToBoard(mx, my);
            if (row >= 0 && col >= 0 && gGame.At(row, col) == Stone::None) {
                if (row != gGame.HoverRow() || col != gGame.HoverCol()) {
                    gGame.SetHover(row, col);
                    InvalidateRect(hwnd, &br, FALSE);
                }
            } else if (gGame.HoverRow() >= 0) {
                gGame.SetHover(-1, -1);
                InvalidateRect(hwnd, &br, FALSE);
            }
        } else if (gGame.HoverRow() >= 0) {
            gGame.SetHover(-1, -1);
            InvalidateRect(hwnd, &br, FALSE);
        }
        return 0;
    }

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);

        // 双缓冲
        HDC memDC = CreateCompatibleDC(hdc);
        HBITMAP memBmp = CreateCompatibleBitmap(hdc, WIN_W, WIN_H);
        SelectObject(memDC, memBmp);

        // 背景
        HBRUSH brBg = CreateSolidBrush(CLR_BG);
        FillRect(memDC, &ps.rcPaint, brBg);
        DeleteObject(brBg);

        DrawHeader(memDC);
        DrawStatus(memDC);
        DrawBoard(memDC);
        DrawOverlay(memDC);

        BitBlt(hdc, 0, 0, WIN_W, WIN_H, memDC, 0, 0, SRCCOPY);
        DeleteObject(memBmp);
        DeleteDC(memDC);

        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_CTLCOLORBTN: {
        HDC hdc = (HDC)wp;
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, CLR_TEXT);
        // 按钮颜色按 ID 区分
        HWND btn = (HWND)lp;
        if (btn == gHwndRestart) {
            return (LRESULT)CreateSolidBrush(RGB(200, 150, 70));
        }
        return (LRESULT)CreateSolidBrush(RGB(50, 50, 60));
    }

    case WM_DESTROY:
        DeleteObject(gFontHeader);
        DeleteObject(gFontStatus);
        DeleteObject(gFontBtn);
        DeleteObject(gFontLabel);
        PostQuitMessage(0);
        return 0;

    default:
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    const wchar_t CLASS_NAME[] = L"GomokuWindowClass";

    WNDCLASSW wc = {};
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor       = LoadCursorW(nullptr, IDC_HAND);
    wc.hbrBackground = CreateSolidBrush(CLR_BG);
    RegisterClassW(&wc);

    // 计算居中位置
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    int posX = (screenW - WIN_W) / 2;
    int posY = (screenH - WIN_H) / 2;

    HWND hwnd = CreateWindowExW(
        0, CLASS_NAME, L"五子棋",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        posX, posY, WIN_W, WIN_H,
        nullptr, nullptr, hInstance, nullptr);

    if (!hwnd) return 1;

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg = {};
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    return (int)msg.wParam;
}
