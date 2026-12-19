#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dwmapi.h>
#include <commctrl.h>
#include <iostream>
#include <iomanip>
#include <cmath>
#include <string>
#include <cstdlib>
#include <sstream>
#include <fstream>
#include <vector>
#include <map>
#include <algorithm>

#include "system.hpp"

using namespace std;

// ============================================================
//  Глобальное состояние
// ============================================================
map<int, Client*>        g_clients;
map<int, Master*>        g_masters;
map<int, Administrator*> g_admins;
vector<Service>          g_services;
Warehouse*               g_wh = nullptr;
Schedule*                g_schedule = nullptr;

int g_nextClientId = 1;
int g_nextMasterId = 50;
int g_nextAdminId  = 100;
int g_nextProductId = 1;

// ============================================================
//  Цвета 
// ============================================================
const COLORREF CLR_SIDEBAR_BG    = RGB(30, 41, 59);
const COLORREF CLR_SIDEBAR_HOVER = RGB(51, 65, 85);
const COLORREF CLR_ACCENT        = RGB(59, 130, 246);
const COLORREF CLR_ACCENT_HOVER  = RGB(37, 99, 235);
const COLORREF CLR_SUCCESS       = RGB(16, 185, 129);
const COLORREF CLR_SUCCESS_HOVER = RGB(5, 150, 105);
const COLORREF CLR_WARN          = RGB(245, 158, 11);
const COLORREF CLR_WARN_HOVER    = RGB(217, 119, 6);
const COLORREF CLR_DANGER        = RGB(239, 68, 68);
const COLORREF CLR_DANGER_HOVER  = RGB(220, 38, 38);
const COLORREF CLR_CONTENT_BG    = RGB(241, 245, 249);
const COLORREF CLR_TEXT          = RGB(248, 250, 252);
const COLORREF CLR_TEXT_DARK     = RGB(15, 23, 42);

const int SIDEBAR_W = 220;

#define TAB_ACCOUNTS  101
#define TAB_SERVICES  102
#define TAB_WAREHOUSE 103
#define TAB_SCHEDULE  104
#define TAB_CONFIG    105
#define TAB_EXIT      106

#define ID_SUB_BASE   201
#define ID_SUB_COUNT  10

// ============================================================
//  ButtonStyle
// ============================================================
struct ButtonStyle {
    COLORREF bg;
    COLORREF fg;
    COLORREF hoverBg;
};

map<HWND, ButtonStyle> g_buttonStyles;

HWND hOutput = nullptr;
HWND hSideBtns[6] = {0};
HWND hSubBtns[ID_SUB_COUNT] = {0};
int  g_currentTab = TAB_ACCOUNTS;

HBRUSH g_brushContent = nullptr;
HBRUSH g_brushSide = nullptr;

COLORREF Darken(COLORREF c, double f = 0.85) {
    int r = max(0, (int)(GetRValue(c) * f));
    int g = max(0, (int)(GetGValue(c) * f));
    int b = max(0, (int)(GetBValue(c) * f));
    return RGB(r, g, b);
}

void RegisterButton(HWND hBtn, COLORREF bg, COLORREF fg, COLORREF hover) {
    if (!hBtn) return;
    g_buttonStyles[hBtn] = {bg, fg, hover};
    InvalidateRect(hBtn, nullptr, TRUE);
}

// ============================================================
//  UTF-8 <-> UTF-16
// ============================================================
wstring utf8_to_utf16(const string& utf8) {
    if (utf8.empty()) return wstring();
    int sz = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(), NULL, 0);
    wstring w(sz, 0);
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(), &w[0], sz);
    return w;
}
string utf16_to_utf8(const wstring& utf16) {
    if (utf16.empty()) return string();
    int sz = WideCharToMultiByte(CP_UTF8, 0, utf16.c_str(), (int)utf16.size(), NULL, 0, NULL, NULL);
    string s(sz, 0);
    WideCharToMultiByte(CP_UTF8, 0, utf16.c_str(), (int)utf16.size(), &s[0], sz, NULL, NULL);
    return s;
}

// ============================================================
//  Сохранение / загрузка
// ============================================================
void savePrice() {
    ofstream f("backups/price.csv");
    for (const auto& s : g_services) {
        f << s.getName() << "," << (s.getPrice().getKopecks() / 100.0);
        for (int i = 0; i < s.getItemCount(); ++i) {
            const ConsumableUsage* u = s.getItem(i);
            f << "," << u->productId << "," << u->qty;
        }
        f << "\n";
    }
}

void saveClients() {
    ofstream f("backups/clients.csv");
    for (const auto& kv : g_clients) {
        Client* c = kv.second;
        f << c->getId() << "," << c->getFullName() << "," << c->getPhone() << "," << c->getEmail() << "\n";
    }
}
void saveMasters() {
    ofstream f("backups/masters.csv");
    for (const auto& kv : g_masters) {
        Master* m = kv.second;
        f << m->getId() << "," << m->getFullName() << "," << m->getPhone() << "," << m->getEmail() << ","
          << (m->getSalary().getKopecks() / 100.0) << "," << m->getSpecialization() << "," << m->getLevel() << "\n";
    }
}
void saveAdmins() {
    ofstream f("backups/admins.csv");
    for (const auto& kv : g_admins) {
        Administrator* a = kv.second;
        f << a->getId() << "," << a->getFullName() << "," << a->getPhone() << "," << a->getEmail() << ","
          << (a->getSalary().getKopecks() / 100.0) << "," << a->getAccessLevel() << "\n";
    }
}
void saveWarehouse() {
    ofstream f("backups/warehouse.csv");
    for (int i = 0; i < g_wh->getCount(); ++i) {
        Product* p = g_wh->getProduct(i);
        int type = dynamic_cast<Consumable*>(p) ? 1 : 2;
        f << type << "," << p->getId() << "," << p->getName() << ","
          << (p->getPrice().getKopecks() / 100.0) << "," << p->getQuantity() << "\n";
    }
}
void saveSchedule() {
    ofstream f("backups/schedule.csv");
    for (int i = 0; i < g_schedule->getCount(); ++i) {
        Appointment* a = g_schedule->getAppointment(i);
        f << a->getId() << ","
          << a->getStart().getYear() << "," << a->getStart().getMonth() << "," << a->getStart().getDay() << ","
          << a->getStart().getHour() << "," << a->getStart().getMinute() << ","
          << a->getClient()->getId() << "," << a->getMaster()->getId() << ","
          << a->getService().getName() << "," << (int)a->getStatus() << "\n";
    }
}

void saveAll() {
    system("if not exist backups mkdir backups");
    saveClients(); saveMasters(); saveAdmins(); saveWarehouse(); saveSchedule(); savePrice();
}

void loadPrice() {
    ifstream f("backups/price.csv");
    if (!f.is_open()) {
        g_services.push_back(Service("Стрижка", Money(1500)));
        g_services.push_back(Service("Окрашивание", Money(4000)));
        savePrice();
        return;
    }
    string line;
    while (getline(f, line)) {
        if (line.empty()) continue;
        vector<string> parts;
        stringstream ss(line);
        string tok;
        while (getline(ss, tok, ',')) parts.push_back(tok);
        if (parts.size() < 2) continue;
        Service srv(parts[0].c_str(), Money(stod(parts[1])));
        for (size_t i = 2; i + 1 < parts.size(); i += 2)
            srv.addConsumable(stoi(parts[i]), stoi(parts[i + 1]));
        g_services.push_back(srv);
    }
}

void loadAll() {
    system("if not exist backups mkdir backups");
    loadPrice();

    string line;
    ifstream fc("backups/clients.csv");
    while (getline(fc, line)) {
        if (line.empty()) continue;
        stringstream ss(line); string id, name, phone, email;
        getline(ss, id, ','); getline(ss, name, ','); getline(ss, phone, ','); getline(ss, email, ',');
        g_clients[stoi(id)] = new Client(stoi(id), name.c_str(), phone.c_str(), email.c_str());
    }
    ifstream fm("backups/masters.csv");
    while (getline(fm, line)) {
        if (line.empty()) continue;
        stringstream ss(line); string id, name, phone, email, salary, spec, lvl;
        getline(ss, id, ','); getline(ss, name, ','); getline(ss, phone, ','); getline(ss, email, ',');
        getline(ss, salary, ','); getline(ss, spec, ','); getline(ss, lvl, ',');
        g_masters[stoi(id)] = new Master(stoi(id), name.c_str(), phone.c_str(), email.c_str(),
                                         Money(stod(salary)), spec.c_str(), stoi(lvl));
    }
    ifstream fa("backups/admins.csv");
    while (getline(fa, line)) {
        if (line.empty()) continue;
        stringstream ss(line); string id, name, phone, email, salary, access;
        getline(ss, id, ','); getline(ss, name, ','); getline(ss, phone, ','); getline(ss, email, ',');
        getline(ss, salary, ','); getline(ss, access, ',');
        g_admins[stoi(id)] = new Administrator(stoi(id), name.c_str(), phone.c_str(), email.c_str(),
                                               Money(stod(salary)), stoi(access));
    }
    ifstream fw("backups/warehouse.csv");
    while (getline(fw, line)) {
        if (line.empty()) continue;
        stringstream ss(line); string type, id, name, price, qty;
        getline(ss, type, ','); getline(ss, id, ','); getline(ss, name, ',');
        getline(ss, price, ','); getline(ss, qty, ',');
        if (stoi(type) == 1)
            g_wh->addProduct(new Consumable(stoi(id), name.c_str(), Money(stod(price)), stoi(qty), 5));
        else
            g_wh->addProduct(new RetailProduct(stoi(id), name.c_str(), Money(stod(price)), stoi(qty), "Brand", 1.5));
    }
    ifstream fs("backups/schedule.csv");
    while (getline(fs, line)) {
        if (line.empty()) continue;
        stringstream ss(line);
        string idStr, y, mo, d, h, mi, cidStr, midStr, srvName, statusStr;
        getline(ss, idStr, ','); getline(ss, y, ','); getline(ss, mo, ','); getline(ss, d, ',');
        getline(ss, h, ','); getline(ss, mi, ','); getline(ss, cidStr, ','); getline(ss, midStr, ',');
        getline(ss, srvName, ','); getline(ss, statusStr, ',');

        Client* c = g_clients.count(stoi(cidStr)) ? g_clients[stoi(cidStr)] : nullptr;
        Master* m = g_masters.count(stoi(midStr)) ? g_masters[stoi(midStr)] : nullptr;
        Service srv(srvName.c_str(), Money(0));
        for (auto& s : g_services)
            if (string(s.getName()) == srvName) srv = s;

        if (c && m) {
            Appointment a(stoi(idStr), c, m, srv,
                DateTime(stoi(y), stoi(mo), stoi(d), stoi(h), stoi(mi)),
                DateTime(stoi(y), stoi(mo), stoi(d), stoi(h) + 1, stoi(mi)));
            a.setStatus((Status)stoi(statusStr));
            g_schedule->addAppointment(a);
        }
    }
    // Обновляем счётчики ID
    g_nextClientId = 1;
    for (auto& kv : g_clients) g_nextClientId = max(g_nextClientId, kv.first + 1);
    g_nextMasterId = 50;
    for (auto& kv : g_masters) g_nextMasterId = max(g_nextMasterId, kv.first + 1);
    g_nextAdminId = 100;
    for (auto& kv : g_admins) g_nextAdminId = max(g_nextAdminId, kv.first + 1);
    g_nextProductId = 1;
    for (int i = 0; i < g_wh->getCount(); ++i)
        g_nextProductId = max(g_nextProductId, g_wh->getProduct(i)->getId() + 1);
}

// ============================================================
//  Формы с несколькими полями
// ============================================================
struct FieldSpec {
    wstring label;
    wstring defaultValue;
};

struct FormState {
    vector<FieldSpec> fields;
    vector<HWND> edits;
    bool done = false;
    bool cancelled = true;
    vector<wstring> result;
};
static FormState* g_formState = nullptr;

LRESULT CALLBACK FormWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            int y = 20;
            for (size_t i = 0; i < g_formState->fields.size(); ++i) {
                CreateWindowW(L"STATIC", g_formState->fields[i].label.c_str(),
                    WS_VISIBLE | WS_CHILD, 20, y + 4, 150, 22, hwnd, NULL, NULL, NULL);
                HWND hEdit = CreateWindowW(L"EDIT", g_formState->fields[i].defaultValue.c_str(),
                    WS_VISIBLE | WS_CHILD | WS_BORDER | ES_AUTOHSCROLL,
                    180, y, 280, 26, hwnd, (HMENU)(INT_PTR)(100 + i), NULL, NULL);
                g_formState->edits.push_back(hEdit);
                y += 40;
            }
            CreateWindowW(L"BUTTON", L"OK", WS_VISIBLE | WS_CHILD | BS_DEFPUSHBUTTON,
                180, y + 15, 120, 34, hwnd, (HMENU)1, NULL, NULL);
            CreateWindowW(L"BUTTON", L"Отмена", WS_VISIBLE | WS_CHILD,
                310, y + 15, 120, 34, hwnd, (HMENU)2, NULL, NULL);
            if (!g_formState->edits.empty())
                SetFocus(g_formState->edits[0]);
            break;
        }
        case WM_COMMAND: {
            int id = LOWORD(wParam);
            if (id == 1) {
                g_formState->result.clear();
                for (HWND hEdit : g_formState->edits) {
                    wchar_t buf[512];
                    GetWindowTextW(hEdit, buf, 512);
                    g_formState->result.push_back(buf);
                }
                g_formState->done = true;
                g_formState->cancelled = false;
                DestroyWindow(hwnd);
            } else if (id == 2) {
                g_formState->done = true;
                g_formState->cancelled = true;
                DestroyWindow(hwnd);
            }
            break;
        }
        case WM_CLOSE:
            g_formState->done = true;
            g_formState->cancelled = true;
            DestroyWindow(hwnd);
            break;
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
    return 0;
}

vector<wstring> ShowForm(HWND parent, const wstring& title, const vector<FieldSpec>& fields) {
    FormState state;
    state.fields = fields;
    g_formState = &state;

    static bool classRegistered = false;
    if (!classRegistered) {
        WNDCLASSW wc = {0};
        wc.lpfnWndProc = FormWndProc;
        wc.hInstance = GetModuleHandle(NULL);
        wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        wc.lpszClassName = L"FormDialogClass";
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        RegisterClassW(&wc);
        classRegistered = true;
    }

    int height = 30 + (int)fields.size() * 40 + 90;
    HWND hwnd = CreateWindowExW(WS_EX_DLGMODALFRAME, L"FormDialogClass", title.c_str(),
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, 500, height, parent, NULL, GetModuleHandle(NULL), NULL);

    RECT rc, rcParent;
    GetWindowRect(hwnd, &rc);
    GetWindowRect(parent, &rcParent);
    int x = rcParent.left + (rcParent.right - rcParent.left - (rc.right - rc.left)) / 2;
    int y = rcParent.top + (rcParent.bottom - rcParent.top - (rc.bottom - rc.top)) / 2;
    SetWindowPos(hwnd, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);

    UpdateWindow(hwnd);

    MSG msg;
    while (!state.done && GetMessageW(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    g_formState = nullptr;
    return state.cancelled ? vector<wstring>() : state.result;
}

wstring PromptSingle(HWND parent, const wstring& title, const wstring& label, const wstring& def = L"") {
    auto r = ShowForm(parent, title, {{label, def}});
    return r.empty() ? wstring() : r[0];
}

// ============================================================
//  Таблицы для вывода
// ============================================================
wstring getClientsTable() {
    wstringstream wss;
    wss << L"=== КЛИЕНТЫ ===\r\n";
    wss << left << setw(5) << L"ID" << setw(22) << L"Имя" << setw(18) << L"Телефон" << L"Email\r\n";
    wss << wstring(80, L'-') << L"\r\n";
    for (const auto& kv : g_clients) {
        Client* c = kv.second;
        wss << left << setw(5) << c->getId()
            << setw(22) << utf8_to_utf16(c->getFullName())
            << setw(18) << utf8_to_utf16(c->getPhone())
            << utf8_to_utf16(c->getEmail()) << L"\r\n";
    }
    return wss.str();
}

wstring getMastersTable() {
    wstringstream wss;
    wss << L"=== МАСТЕРА ===\r\n";
    wss << left << setw(5) << L"ID" << setw(22) << L"Имя" << setw(10) << L"Ур." << setw(12) << L"Оклад" << setw(16) << L"Спец." << L"\r\n";
    wss << wstring(80, L'-') << L"\r\n";
    for (const auto& kv : g_masters) {
        Master* m = kv.second;
        wss << left << setw(5) << m->getId()
            << setw(22) << utf8_to_utf16(m->getFullName())
            << setw(10) << m->getLevel()
            << setw(12) << (m->getSalary().getKopecks() / 100.0)
            << setw(16) << utf8_to_utf16(m->getSpecialization()) << L"\r\n";
    }
    return wss.str();
}

wstring getAdminsTable() {
    wstringstream wss;
    wss << L"=== АДМИНИСТРАТОРЫ ===\r\n";
    wss << left << setw(5) << L"ID" << setw(22) << L"Имя" << setw(15) << L"Доступ" << L"\r\n";
    wss << wstring(50, L'-') << L"\r\n";
    for (const auto& kv : g_admins) {
        Administrator* a = kv.second;
        wss << left << setw(5) << a->getId()
            << setw(22) << utf8_to_utf16(a->getFullName())
            << setw(15) << a->getAccessLevel() << L"\r\n";
    }
    return wss.str();
}

wstring getServicesTable() {
    wstringstream wss;
    wss << L"=== УСЛУГИ ===\r\n";
    wss << left << setw(5) << L"#" << setw(28) << L"Название" << setw(12) << L"Цена" << L"Расходники\r\n";
    wss << wstring(70, L'-') << L"\r\n";
    for (size_t i = 0; i < g_services.size(); ++i) {
        wss << left << setw(5) << (i + 1)
            << setw(28) << utf8_to_utf16(g_services[i].getName())
            << setw(12) << (g_services[i].getPrice().getKopecks() / 100.0);
        for (int j = 0; j < g_services[i].getItemCount(); ++j) {
            const ConsumableUsage* u = g_services[i].getItem(j);
            wss << L"id=" << u->productId << L" x" << u->qty << L" ";
        }
        wss << L"\r\n";
    }
    return wss.str();
}

wstring getWarehouseTable() {
    wstringstream wss;
    wss << L"=== СКЛАД ===\r\n";
    wss << left << setw(5) << L"ID" << setw(26) << L"Название" << setw(22) << L"Категория"
        << setw(10) << L"Кол-во" << setw(12) << L"Цена" << L"\r\n";
    wss << wstring(80, L'-') << L"\r\n";
    for (int i = 0; i < g_wh->getCount(); ++i) {
        Product* p = g_wh->getProduct(i);
        wss << left << setw(5) << p->getId()
            << setw(26) << utf8_to_utf16(p->getName())
            << setw(22) << utf8_to_utf16(p->getCategory())
            << setw(10) << p->getQuantity()
            << setw(12) << (p->getPrice().getKopecks() / 100.0) << L"\r\n";
    }
    wss << L"\r\nИтого: " << (g_wh->getTotalValue().getKopecks() / 100.0) << L"\r\n";
    return wss.str();
}

wstring getScheduleTable() {
    wstringstream wss;
    wss << L"=== РАСПИСАНИЕ ===\r\n";
    wss << left << setw(5) << L"ID" << setw(20) << L"Время" << setw(20) << L"Клиент"
        << setw(20) << L"Мастер" << setw(18) << L"Услуга" << L"Статус\r\n";
    wss << wstring(95, L'-') << L"\r\n";
    for (int i = 0; i < g_schedule->getCount(); ++i) {
        Appointment* a = g_schedule->getAppointment(i);
        stringstream timeSs; timeSs << a->getStart();
        wstring status = (a->getStatus() == PLANNED) ? L"План" :
                         (a->getStatus() == COMPLETED ? L"Готово" : L"Отмена");
        wss << left << setw(5) << a->getId()
            << setw(20) << utf8_to_utf16(timeSs.str())
            << setw(20) << utf8_to_utf16(a->getClient()->getFullName())
            << setw(20) << utf8_to_utf16(a->getMaster()->getFullName())
            << setw(18) << utf8_to_utf16(a->getService().getName())
            << status << L"\r\n";
    }
    return wss.str();
}

// ============================================================
//  Toolbar
// ============================================================
void SetupToolbar(int tab) {
    for (int i = 0; i < ID_SUB_COUNT; ++i) ShowWindow(hSubBtns[i], SW_HIDE);

    auto setup = [&](int idx, const wstring& label, COLORREF bg, COLORREF hover) {
        SetWindowTextW(hSubBtns[idx], label.c_str());
        RegisterButton(hSubBtns[idx], bg, CLR_TEXT, hover);
        ShowWindow(hSubBtns[idx], SW_SHOW);
    };

    if (tab == TAB_ACCOUNTS) {
        setup(0, L"Клиенты",   CLR_ACCENT,  CLR_ACCENT_HOVER);
        setup(1, L"Мастера",   CLR_ACCENT,  CLR_ACCENT_HOVER);
        setup(2, L"Админы",    CLR_ACCENT,  CLR_ACCENT_HOVER);
        setup(3, L"+ Клиент",  CLR_SUCCESS, CLR_SUCCESS_HOVER);
        setup(4, L"+ Мастер",  CLR_SUCCESS, CLR_SUCCESS_HOVER);
        setup(5, L"+ Админ",   CLR_SUCCESS, CLR_SUCCESS_HOVER);
        setup(6, L"Изменить",  CLR_WARN,    CLR_WARN_HOVER);
        setup(7, L"Удалить",   CLR_DANGER,  CLR_DANGER_HOVER);
    } else if (tab == TAB_SERVICES) {
        setup(0, L"Все услуги", CLR_ACCENT,  CLR_ACCENT_HOVER);
        setup(1, L"+ Услуга",   CLR_SUCCESS, CLR_SUCCESS_HOVER);
        setup(2, L"Удалить",    CLR_DANGER,  CLR_DANGER_HOVER);
    } else if (tab == TAB_WAREHOUSE) {
        setup(0, L"Показать",   CLR_ACCENT,  CLR_ACCENT_HOVER);
        setup(1, L"+ Товар",    CLR_SUCCESS, CLR_SUCCESS_HOVER);
        setup(2, L"Изменить",   CLR_WARN,    CLR_WARN_HOVER);
        setup(3, L"Удалить",    CLR_DANGER,  CLR_DANGER_HOVER);
    } else if (tab == TAB_SCHEDULE) {
        setup(0, L"Показать",   CLR_ACCENT,  CLR_ACCENT_HOVER);
        setup(1, L"+ Запись",   CLR_SUCCESS, CLR_SUCCESS_HOVER);
        setup(2, L"Завершить",  CLR_WARN,    CLR_WARN_HOVER);
        setup(3, L"Отменить",   CLR_DANGER,  CLR_DANGER_HOVER);
        setup(4, L"Удалить",    CLR_DANGER,  CLR_DANGER_HOVER);
    } else if (tab == TAB_CONFIG) {
        setup(0, L"Показать",   CLR_ACCENT,  CLR_ACCENT_HOVER);
    }
}

void UpdateSidebar(int activeTab) {
    for (int i = 0; i < 5; ++i) {
        int tabId = TAB_ACCOUNTS + i;
        auto& st = g_buttonStyles[hSideBtns[i]];
        if (tabId == activeTab) {
            st.bg = CLR_ACCENT;
            st.hoverBg = CLR_ACCENT_HOVER;
        } else {
            st.bg = CLR_SIDEBAR_BG;
            st.hoverBg = CLR_SIDEBAR_HOVER;
        }
        InvalidateRect(hSideBtns[i], NULL, TRUE);
    }
}

void SetActiveTab(int tab) {
    g_currentTab = tab;
    UpdateSidebar(tab);
    SetupToolbar(tab);
    SetWindowTextW(hOutput, L"Выберите действие на панели сверху...");
}

// ============================================================
//  WndProc главного окна
// ============================================================
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            g_brushContent = CreateSolidBrush(CLR_CONTENT_BG);
            g_brushSide = CreateSolidBrush(CLR_SIDEBAR_BG);

            HFONT hFont = CreateFontW(-16, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
            HFONT hFontMono = CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                FIXED_PITCH | FF_MODERN, L"Consolas");

            // Заголовок сайдбара
            HWND hTitle = CreateWindowW(L"STATIC", L"Система\nУчёт записей",
                WS_VISIBLE | WS_CHILD, 20, 20, 180, 60, hwnd, (HMENU)999, NULL, NULL);
            SendMessageW(hTitle, WM_SETFONT, (WPARAM)hFont, TRUE);

            const wchar_t* mainNames[] = { L"Аккаунты", L"Услуги", L"Склад", L"Расписание", L"Конфигурация" };
            for (int i = 0; i < 5; ++i) {
                hSideBtns[i] = CreateWindowW(L"BUTTON", mainNames[i],
                    WS_VISIBLE | WS_CHILD | BS_OWNERDRAW,
                    10, 100 + i * 48, 200, 40, hwnd,
                    (HMENU)(INT_PTR)(TAB_ACCOUNTS + i), NULL, NULL);
                SendMessageW(hSideBtns[i], WM_SETFONT, (WPARAM)hFont, TRUE);
            }
            hSideBtns[5] = CreateWindowW(L"BUTTON", L"Выход",
                WS_VISIBLE | WS_CHILD | BS_OWNERDRAW,
                10, 100 + 5 * 48, 200, 40, hwnd,
                (HMENU)(INT_PTR)TAB_EXIT, NULL, NULL);
            SendMessageW(hSideBtns[5], WM_SETFONT, (WPARAM)hFont, TRUE);
            RegisterButton(hSideBtns[5], CLR_DANGER, CLR_TEXT, CLR_DANGER_HOVER);

            for (int i = 0; i < 5; ++i)
                RegisterButton(hSideBtns[i], CLR_SIDEBAR_BG, CLR_TEXT, CLR_SIDEBAR_HOVER);

            // Sub-кнопки
            const int SUB_W = 140, SUB_H = 34, GAP = 6;
            for (int i = 0; i < ID_SUB_COUNT; ++i) {
                int row = i / 5;
                int col = i % 5;
                hSubBtns[i] = CreateWindowW(L"BUTTON", L"",
                    WS_CHILD | BS_OWNERDRAW,
                    SIDEBAR_W + 20 + col * (SUB_W + GAP),
                    20 + row * (SUB_H + GAP),
                    SUB_W, SUB_H, hwnd,
                    (HMENU)(INT_PTR)(ID_SUB_BASE + i), NULL, NULL);
                SendMessageW(hSubBtns[i], WM_SETFONT, (WPARAM)hFont, TRUE);
            }

            // Output
            hOutput = CreateWindowExW(0, L"EDIT", L"",
                WS_VISIBLE | WS_CHILD | WS_BORDER | WS_VSCROLL | WS_HSCROLL |
                ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_AUTOHSCROLL,
                SIDEBAR_W + 20, 110, 800, 600, hwnd, NULL, NULL, NULL);
            SendMessageW(hOutput, WM_SETFONT, (WPARAM)hFontMono, TRUE);

            SetActiveTab(TAB_ACCOUNTS);
            break;
        }
        case WM_SIZE: {
            int w = LOWORD(lParam);
            int h = HIWORD(lParam);
            if (hOutput)
                MoveWindow(hOutput, SIDEBAR_W + 20, 110, w - SIDEBAR_W - 40, h - 130, TRUE);
            break;
        }
        case WM_DRAWITEM: {
            LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lParam;
            auto it = g_buttonStyles.find(dis->hwndItem);
            if (it == g_buttonStyles.end()) return DefWindowProcW(hwnd, msg, wParam, lParam);
            ButtonStyle& st = it->second;
            bool pressed = (dis->itemState & ODS_SELECTED) != 0;
            COLORREF bg = pressed ? st.hoverBg : st.bg;

            HBRUSH hBrush = CreateSolidBrush(bg);
            HPEN hPen = CreatePen(PS_SOLID, 0, bg);
            HGDIOBJ oldBrush = SelectObject(dis->hDC, hBrush);
            HGDIOBJ oldPen = SelectObject(dis->hDC, hPen);
            RoundRect(dis->hDC, dis->rcItem.left, dis->rcItem.top,
                      dis->rcItem.right, dis->rcItem.bottom, 8, 8);
            SelectObject(dis->hDC, oldBrush);
            SelectObject(dis->hDC, oldPen);
            DeleteObject(hBrush);
            DeleteObject(hPen);

            wchar_t text[256];
            GetWindowTextW(dis->hwndItem, text, 256);
            SetBkMode(dis->hDC, TRANSPARENT);
            SetTextColor(dis->hDC, st.fg);
            HFONT hf = (HFONT)SendMessageW(dis->hwndItem, WM_GETFONT, 0, 0);
            HGDIOBJ oldFont = SelectObject(dis->hDC, hf);
            DrawTextW(dis->hDC, text, -1, &dis->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(dis->hDC, oldFont);
            return TRUE;
        }
        case WM_CTLCOLORSTATIC: {
            HDC hdc = (HDC)wParam;
            HWND hStatic = (HWND)lParam;
            if (hStatic == (HWND)GetDlgItem(hwnd, 999)) {
                SetBkMode(hdc, TRANSPARENT);
                SetTextColor(hdc, CLR_TEXT);
                return (LRESULT)g_brushSide;
            }
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        }
        case WM_CTLCOLOREDIT: {
            HDC hdc = (HDC)wParam;
            SetBkColor(hdc, RGB(255, 255, 255));
            SetTextColor(hdc, CLR_TEXT_DARK);
            static HBRUSH hWhite = CreateSolidBrush(RGB(255, 255, 255));
            return (LRESULT)hWhite;
        }
        case WM_COMMAND: {
            int id = LOWORD(wParam);
            wstring resultText;

            if (id >= TAB_ACCOUNTS && id <= TAB_CONFIG) {
                SetActiveTab(id);
                return 0;
            }
            if (id == TAB_EXIT) {
                DestroyWindow(hwnd);
                return 0;
            }

            if (id >= ID_SUB_BASE && id < ID_SUB_BASE + ID_SUB_COUNT) {
                int sub = id - ID_SUB_BASE;

                // ============ АККАУНТЫ ============
                if (g_currentTab == TAB_ACCOUNTS) {
                    if (sub == 0) resultText = getClientsTable();
                    else if (sub == 1) resultText = getMastersTable();
                    else if (sub == 2) resultText = getAdminsTable();
                    else if (sub == 3) { // + Клиент
                        auto r = ShowForm(hwnd, L"Новый клиент", {
                            {L"ФИО:", L"Иван Иванов"},
                            {L"Телефон:", L"+7-900-000-00-00"},
                            {L"Email:", L"client@mail.ru"}
                        });
                        if (!r.empty() && !r[0].empty()) {
                            int id2 = g_nextClientId++;
                            g_clients[id2] = new Client(id2, utf16_to_utf8(r[0]).c_str(),
                                utf16_to_utf8(r[1]).c_str(), utf16_to_utf8(r[2]).c_str());
                            saveAll();
                            resultText = L"OK: клиент добавлен (ID " + to_wstring(id2) + L")";
                        } else resultText = L"Отменено.";
                    }
                    else if (sub == 4) { // + Мастер
                        auto r = ShowForm(hwnd, L"Новый мастер", {
                            {L"ФИО:", L"Анна Петрова"},
                            {L"Телефон:", L"+7-900-000-00-00"},
                            {L"Email:", L"master@mail.ru"},
                            {L"Оклад:", L"30000"},
                            {L"Специализация:", L"Парикмахер"},
                            {L"Уровень (1-5):", L"1"}
                        });
                        if (!r.empty() && !r[0].empty()) {
                            int id2 = g_nextMasterId++;
                            try {
                                g_masters[id2] = new Master(id2,
                                    utf16_to_utf8(r[0]).c_str(),
                                    utf16_to_utf8(r[1]).c_str(),
                                    utf16_to_utf8(r[2]).c_str(),
                                    Money(stod(utf16_to_utf8(r[3]))),
                                    utf16_to_utf8(r[4]).c_str(),
                                    stoi(utf16_to_utf8(r[5])));
                                saveAll();
                                resultText = L"OK: мастер добавлен (ID " + to_wstring(id2) + L")";
                            } catch (...) { resultText = L"Ошибка: проверьте числа."; }
                        } else resultText = L"Отменено.";
                    }
                    else if (sub == 5) { // + Админ
                        auto r = ShowForm(hwnd, L"Новый администратор", {
                            {L"ФИО:", L"Ольга Смирнова"},
                            {L"Телефон:", L"+7-900-000-00-00"},
                            {L"Email:", L"admin@mail.ru"},
                            {L"Оклад:", L"40000"},
                            {L"Уровень доступа:", L"5"}
                        });
                        if (!r.empty() && !r[0].empty()) {
                            int id2 = g_nextAdminId++;
                            try {
                                g_admins[id2] = new Administrator(id2,
                                    utf16_to_utf8(r[0]).c_str(),
                                    utf16_to_utf8(r[1]).c_str(),
                                    utf16_to_utf8(r[2]).c_str(),
                                    Money(stod(utf16_to_utf8(r[3]))),
                                    stoi(utf16_to_utf8(r[4])));
                                saveAll();
                                resultText = L"OK: админ добавлен (ID " + to_wstring(id2) + L")";
                            } catch (...) { resultText = L"Ошибка: проверьте числа."; }
                        } else resultText = L"Отменено.";
                    }
                    else if (sub == 6) { // Изменить
                        auto r = ShowForm(hwnd, L"Редактировать", {
                            {L"Кого (client/master/admin):", L"client"},
                            {L"ID:", L"1"},
                            {L"Новое ФИО:", L""},
                            {L"Новый телефон:", L""},
                            {L"Новый email:", L""}
                        });
                        if (!r.empty() && r.size() >= 5) {
                            string who = utf16_to_utf8(r[0]);
                            try {
                                int id2 = stoi(utf16_to_utf8(r[1]));
                                string nm = utf16_to_utf8(r[2]);
                                string ph = utf16_to_utf8(r[3]);
                                string em = utf16_to_utf8(r[4]);
                                if (who == "client" && g_clients.count(id2)) {
                                    if (!nm.empty()) g_clients[id2]->setFullName(nm.c_str());
                                    if (!ph.empty()) g_clients[id2]->setPhone(ph.c_str());
                                    if (!em.empty()) g_clients[id2]->setEmail(em.c_str());
                                    saveAll(); resultText = L"OK: клиент обновлён.";
                                } else if (who == "master" && g_masters.count(id2)) {
                                    if (!nm.empty()) g_masters[id2]->setFullName(nm.c_str());
                                    if (!ph.empty()) g_masters[id2]->setPhone(ph.c_str());
                                    if (!em.empty()) g_masters[id2]->setEmail(em.c_str());
                                    saveAll(); resultText = L"OK: мастер обновлён.";
                                } else if (who == "admin" && g_admins.count(id2)) {
                                    if (!nm.empty()) g_admins[id2]->setFullName(nm.c_str());
                                    if (!ph.empty()) g_admins[id2]->setPhone(ph.c_str());
                                    if (!em.empty()) g_admins[id2]->setEmail(em.c_str());
                                    saveAll(); resultText = L"OK: админ обновлён.";
                                } else resultText = L"Ошибка: не найдено.";
                            } catch (...) { resultText = L"Ошибка ввода."; }
                        } else resultText = L"Отменено.";
                    }
                    else if (sub == 7) { // Удалить
                        auto r = ShowForm(hwnd, L"Удалить", {
                            {L"Кого (client/master/admin):", L"client"},
                            {L"ID:", L"1"}
                        });
                        if (!r.empty() && r.size() >= 2) {
                            string who = utf16_to_utf8(r[0]);
                            try {
                                int id2 = stoi(utf16_to_utf8(r[1]));
                                bool ok = false;
                                if (who == "client" && g_clients.count(id2)) {
                                    g_schedule->removeByClient(g_clients[id2]);
                                    delete g_clients[id2]; g_clients.erase(id2); ok = true;
                                } else if (who == "master" && g_masters.count(id2)) {
                                    g_schedule->removeByMaster(g_masters[id2]);
                                    delete g_masters[id2]; g_masters.erase(id2); ok = true;
                                } else if (who == "admin" && g_admins.count(id2)) {
                                    delete g_admins[id2]; g_admins.erase(id2); ok = true;
                                }
                                if (ok) { saveAll(); resultText = L"OK: удалено."; }
                                else resultText = L"Не найдено.";
                            } catch (...) { resultText = L"Ошибка ввода."; }
                        } else resultText = L"Отменено.";
                    }
                }

                // ============ УСЛУГИ ============
                else if (g_currentTab == TAB_SERVICES) {
                    if (sub == 0) resultText = getServicesTable();
                    else if (sub == 1) { // + Услуга
                        auto r = ShowForm(hwnd, L"Новая услуга", {
                            {L"Название услуги:", L"Новая услуга"},
                            {L"Цена:", L"1000"},
                            {L"ID расходника (пусто = без расходника):", L""},
                            {L"Количество расходника:", L"1"}
                        });
                        if (!r.empty() && !r[0].empty()) {
                            try {
                                Service srv(utf16_to_utf8(r[0]).c_str(),
                                            Money(stod(utf16_to_utf8(r[1]))));
                                string pidStr = utf16_to_utf8(r[2]);
                                if (!pidStr.empty()) {
                                    srv.addConsumable(stoi(pidStr), stoi(utf16_to_utf8(r[3])));
                                }
                                g_services.push_back(srv);
                                saveAll();
                                resultText = L"OK: услуга создана: " + r[0];
                            } catch (...) { resultText = L"Ошибка: проверьте числа."; }
                        } else resultText = L"Отменено.";
                    }
                    else if (sub == 2) { // Удалить услугу
                        auto r = ShowForm(hwnd, L"Удалить услугу", {
                            {L"Название услуги:", L""}
                        });
                        if (!r.empty() && !r[0].empty()) {
                            string name = utf16_to_utf8(r[0]);
                            bool found = false;
                            for (size_t i = 0; i < g_services.size(); ++i) {
                                if (string(g_services[i].getName()) == name) {
                                    g_services.erase(g_services.begin() + i);
                                    found = true; break;
                                }
                            }
                            if (found) { saveAll(); resultText = L"OK: услуга удалена."; }
                            else resultText = L"Услуга не найдена.";
                        } else resultText = L"Отменено.";
                    }
                }

                // ============ СКЛАД ============
                else if (g_currentTab == TAB_WAREHOUSE) {
                    if (sub == 0) resultText = getWarehouseTable();
                    else if (sub == 1) { // + Товар
                        auto r = ShowForm(hwnd, L"Новый товар", {
                            {L"Название:", L"Товар"},
                            {L"Цена:", L"100"},
                            {L"Количество:", L"10"},
                            {L"Тип (1-расходник, 2-товар):", L"1"},
                            {L"Мин. остаток (для расходника):", L"5"},
                            {L"Бренд (для товара):", L"Brand"}
                        });
                        if (!r.empty() && !r[0].empty()) {
                            try {
                                int id2 = g_nextProductId++;
                                string nm = utf16_to_utf8(r[0]);
                                Money price(stod(utf16_to_utf8(r[1])));
                                int qty = stoi(utf16_to_utf8(r[2]));
                                int type = stoi(utf16_to_utf8(r[3]));
                                if (type == 1) {
                                    int ms = stoi(utf16_to_utf8(r[4]));
                                    g_wh->addProduct(new Consumable(id2, nm.c_str(), price, qty, ms));
                                } else {
                                    string br = utf16_to_utf8(r[5]);
                                    g_wh->addProduct(new RetailProduct(id2, nm.c_str(), price, qty, br.c_str(), 1.5));
                                }
                                saveAll();
                                resultText = L"OK: товар добавлен (ID " + to_wstring(id2) + L")";
                            } catch (...) { resultText = L"Ошибка: проверьте числа."; }
                        } else resultText = L"Отменено.";
                    }
                    else if (sub == 2) { // Изменить
                        auto r = ShowForm(hwnd, L"Редактировать товар", {
                            {L"ID товара:", L"1"},
                            {L"Новое название (пусто = не менять):", L""},
                            {L"Новая цена (пусто = не менять):", L""},
                            {L"Новое количество (пусто = не менять):", L""}
                        });
                        if (!r.empty() && r.size() >= 4) {
                            try {
                                Product* p = g_wh->findById(stoi(utf16_to_utf8(r[0])));
                                if (p) {
                                    if (!r[1].empty()) p->setName(utf16_to_utf8(r[1]).c_str());
                                    if (!r[2].empty()) p->setPrice(Money(stod(utf16_to_utf8(r[2]))));
                                    if (!r[3].empty()) p->setQuantity(stoi(utf16_to_utf8(r[3])));
                                    saveAll();
                                    resultText = L"OK: товар обновлён.";
                                } else resultText = L"Товар не найден.";
                            } catch (...) { resultText = L"Ошибка ввода."; }
                        } else resultText = L"Отменено.";
                    }
                    else if (sub == 3) { // Удалить
                        auto r = ShowForm(hwnd, L"Удалить товар", {
                            {L"ID товара:", L"1"}
                        });
                        if (!r.empty() && !r[0].empty()) {
                            try {
                                if (g_wh->removeProduct(stoi(utf16_to_utf8(r[0])))) {
                                    saveAll(); resultText = L"OK: товар удалён.";
                                } else resultText = L"Товар не найден.";
                            } catch (...) { resultText = L"Ошибка ввода."; }
                        } else resultText = L"Отменено.";
                    }
                }

                // ============ РАСПИСАНИЕ ============
                else if (g_currentTab == TAB_SCHEDULE) {
                    if (sub == 0) resultText = getScheduleTable();
                    else if (sub == 1) { // + Запись
                        if (g_clients.empty() || g_masters.empty() || g_services.empty()) {
                            resultText = L"Нужны клиенты, мастера и услуги.";
                        } else {
                            // Показать списки в output
                            wstringstream info;
                            info << L"Клиенты:\r\n";
                            for (auto& kv : g_clients)
                                info << L"  " << kv.first << L" - " << utf8_to_utf16(kv.second->getFullName()) << L"\r\n";
                            info << L"Мастера:\r\n";
                            for (auto& kv : g_masters)
                                info << L"  " << kv.first << L" - " << utf8_to_utf16(kv.second->getFullName()) << L"\r\n";
                            info << L"Услуги:\r\n";
                            for (size_t i = 0; i < g_services.size(); ++i)
                                info << L"  " << utf8_to_utf16(g_services[i].getName()) << L" - "
                                     << (g_services[i].getPrice().getKopecks() / 100.0) << L"\r\n";
                            SetWindowTextW(hOutput, info.str().c_str());

                            auto r = ShowForm(hwnd, L"Новая запись", {
                                {L"ID клиента:", L"1"},
                                {L"ID мастера:", L"50"},
                                {L"Название услуги:", L"Стрижка"},
                                {L"Дата/время (ГГГГ ММ ДД ЧЧ ММ):", L"2026 12 01 12 00"}
                            });
                            if (!r.empty() && r.size() >= 4) {
                                try {
                                    int cid = stoi(utf16_to_utf8(r[0]));
                                    int mid = stoi(utf16_to_utf8(r[1]));
                                    string srvName = utf16_to_utf8(r[2]);
                                    Client* c = g_clients.count(cid) ? g_clients[cid] : nullptr;
                                    Master* m = g_masters.count(mid) ? g_masters[mid] : nullptr;
                                    Service srv; bool srvFound = false;
                                    for (auto& s : g_services)
                                        if (string(s.getName()) == srvName) { srv = s; srvFound = true; }
                                    if (!c || !m || !srvFound) {
                                        resultText = L"Ошибка: неверный ID или услуга.";
                                    } else {
                                        stringstream ss(utf16_to_utf8(r[3]));
                                        int y, mo, d, h, mi;
                                        ss >> y >> mo >> d >> h >> mi;
                                        if (ss.fail()) { resultText = L"Ошибка формата даты."; }
                                        else {
                                            DateTime start(y, mo, d, h, mi);
                                            if (g_schedule->book(c, m, srv, start, start + 60)) {
                                                saveAll();
                                                resultText = L"OK: запись создана.";
                                            } else resultText = L"Слот занят.";
                                        }
                                    }
                                } catch (...) { resultText = L"Ошибка ввода."; }
                            } else resultText = L"Отменено.";
                        }
                    }
                    else if (sub == 2) { // Завершить
                        auto r = ShowForm(hwnd, L"Завершить запись", {
                            {L"ID записи:", L"1"}
                        });
                        if (!r.empty() && !r[0].empty()) {
                            try {
                                int id2 = stoi(utf16_to_utf8(r[0]));
                                bool found = false;
                                for (int i = 0; i < g_schedule->getCount(); ++i) {
                                    Appointment* a = g_schedule->getAppointment(i);
                                    if (a->getId() == id2) {
                                        found = true;
                                        if (a->complete(*g_wh)) {
                                            saveAll(); resultText = L"OK: запись выполнена.";
                                        } else resultText = L"Не хватает расходников.";
                                        break;
                                    }
                                }
                                if (!found) resultText = L"Запись не найдена.";
                            } catch (...) { resultText = L"Ошибка ввода."; }
                        } else resultText = L"Отменено.";
                    }
                    else if (sub == 3) { // Отменить
                        auto r = ShowForm(hwnd, L"Отменить запись", {
                            {L"ID записи:", L"1"}
                        });
                        if (!r.empty() && !r[0].empty()) {
                            try {
                                int id2 = stoi(utf16_to_utf8(r[0]));
                                bool found = false;
                                for (int i = 0; i < g_schedule->getCount(); ++i) {
                                    Appointment* a = g_schedule->getAppointment(i);
                                    if (a->getId() == id2) { a->cancel(); found = true; saveAll(); break; }
                                }
                                resultText = found ? L"OK: запись отменена." : L"Запись не найдена.";
                            } catch (...) { resultText = L"Ошибка ввода."; }
                        } else resultText = L"Отменено.";
                    }
                    else if (sub == 4) { // Удалить
                        auto r = ShowForm(hwnd, L"Удалить запись", {
                            {L"ID записи:", L"1"}
                        });
                        if (!r.empty() && !r[0].empty()) {
                            try {
                                int id2 = stoi(utf16_to_utf8(r[0]));
                                if (g_schedule->removeById(id2)) { saveAll(); resultText = L"OK: запись удалена."; }
                                else resultText = L"Не найдено.";
                            } catch (...) { resultText = L"Ошибка ввода."; }
                        } else resultText = L"Отменено.";
                    }
                }

                // ============ КОНФИГ ============
                else if (g_currentTab == TAB_CONFIG) {
                    if (sub == 0) {
                        ifstream f("config.txt");
                        wstringstream wss;
                        wss << L"=== CONFIG.TXT ===\r\n";
                        string line;
                        while (getline(f, line)) wss << utf8_to_utf16(line) << L"\r\n";
                        resultText = wss.str();
                    }
                }
            }

            if (!resultText.empty()) SetWindowTextW(hOutput, resultText.c_str());
            break;
        }
        case WM_DESTROY:
            if (g_brushContent) DeleteObject(g_brushContent);
            if (g_brushSide) DeleteObject(g_brushSide);
            for (auto& kv : g_clients) delete kv.second;
            for (auto& kv : g_masters) delete kv.second;
            for (auto& kv : g_admins) delete kv.second;
            delete g_wh;
            delete g_schedule;
            PostQuitMessage(0);
            break;
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
    return 0;
}

// ============================================================
//  Точка входа
// ============================================================
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int) {
    system("chcp 65001 > nul");
    system("if not exist backups mkdir backups");

    g_wh = new Warehouse();
    g_schedule = new Schedule();

    loadAll();

    WNDCLASSW wc = {0};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(CLR_CONTENT_BG);
    wc.lpszClassName = L"OOPApp";
    RegisterClassW(&wc);

    RECT dr; SystemParametersInfoW(SPI_GETWORKAREA, 0, &dr, 0);
    HWND hwnd = CreateWindowW(L"OOPApp", L"Система учёта записей",
        WS_OVERLAPPEDWINDOW,
        0, 0, dr.right - dr.left, dr.bottom - dr.top,
        NULL, NULL, hInstance, NULL);

    // Тёмный заголовок
    BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark));

    ShowWindow(hwnd, SW_SHOWMAXIMIZED);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}