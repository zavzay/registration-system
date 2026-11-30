#include <windows.h>
#include <iostream>
#include <iomanip>
#include <cmath>
#include <string>
#include <cstdlib>
#include <sstream>
#include <fstream>

#include "system.hpp"
#include "list.hpp"

using namespace std;

List<Client*> g_clients;
List<Master*> g_masters;
List<Administrator*> g_admins;
List<Service> g_services;
Warehouse* g_wh = nullptr;
Schedule* g_schedule = nullptr;

HWND hOutput;
HWND hMainBtns[5];
HWND hSubBtns[6];

#define ID_MAIN_ACCOUNTS 101
#define ID_MAIN_WAREHOUSE 102
#define ID_MAIN_SCHEDULE 103
#define ID_MAIN_CONFIG 104
#define ID_MAIN_EXIT 105

#define ID_SUB_1 201
#define ID_SUB_2 202
#define ID_SUB_3 203
#define ID_SUB_4 204
#define ID_SUB_5 205
#define ID_SUB_6 206

wstring utf8_to_utf16(const string& utf8) {
    if (utf8.empty()) return wstring();
    int size_needed = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(), NULL, 0);
    wstring wstrTo(size_needed, 0);
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(), &wstrTo[0], size_needed);
    return wstrTo;
}

string utf16_to_utf8(const wstring& utf16) {
    if (utf16.empty()) return string();
    int size_needed = WideCharToMultiByte(CP_UTF8, 0, utf16.c_str(), (int)utf16.size(), NULL, 0, NULL, NULL);
    string strTo(size_needed, 0);
    WideCharToMultiByte(CP_UTF8, 0, utf16.c_str(), (int)utf16.size(), &strTo[0], size_needed, NULL, NULL);
    return strTo;
}

void saveClients() {
    ofstream f("backups/clients.csv");
    for (int i = 0; i < g_clients.size(); ++i) {
        Client* c = g_clients.at(i);
        f << c->getId() << "," << c->getFullName() << "," << c->getPhone() << "," << c->getEmail() << "\n";
    }
}

void saveMasters() {
    ofstream f("backups/masters.csv");
    for (int i = 0; i < g_masters.size(); ++i) {
        Master* m = g_masters.at(i);
        f << m->getId() << "," << m->getFullName() << "," << m->getPhone() << "," << m->getEmail() << ","
          << (m->getSalary().getKopecks() / 100.0) << "," << m->getSpecialization() << "," << m->getLevel() << "\n";
    }
}

void saveAdmins() {
    ofstream f("backups/admins.csv");
    for (int i = 0; i < g_admins.size(); ++i) {
        Administrator* a = g_admins.at(i);
        f << a->getId() << "," << a->getFullName() << "," << a->getPhone() << "," << a->getEmail() << ","
          << (a->getSalary().getKopecks() / 100.0) << "," << a->getAccessLevel() << "\n";
    }
}

void saveWarehouse() {
    ofstream f("backups/warehouse.csv");
    for (int i = 0; i < g_wh->getCount(); ++i) {
        Product* p = g_wh->getProduct(i);
        int type = dynamic_cast<Consumable*>(p) ? 1 : 2;
        f << type << "," << p->getId() << "," << p->getName() << "," << (p->getPrice().getKopecks() / 100.0) << "," << p->getQuantity() << "\n";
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
    saveClients(); saveMasters(); saveAdmins(); saveWarehouse(); saveSchedule();
}

void loadPrice() {
    ifstream f("backup/price.csv");
    if (!f.is_open()) {
        ofstream out("backup/price.csv");
        out << "Стрижка,1500,1,1\nОкрашивание,4000,2,2\n";
        out.close();
        return;
    }
    string line;
    while (getline(f, line)) {
        if (line.empty()) continue;
        stringstream ss(line);
        string name, priceStr, itemIdStr, qtyStr;
        getline(ss, name, ','); getline(ss, priceStr, ','); getline(ss, itemIdStr, ','); getline(ss, qtyStr, ',');
        Service srv(name.c_str(), Money(stod(priceStr)));
        if (!itemIdStr.empty()) srv.addConsumable(stoi(itemIdStr), stoi(qtyStr));
        g_services.push_back(srv);
    }
}

void loadAll() {
    system("if not exist backups mkdir backups");
    ifstream fc("backups/clients.csv");
    string line;
    while (getline(fc, line)) {
        if (line.empty()) continue;
        stringstream ss(line); string id, name, phone, email;
        getline(ss, id, ','); getline(ss, name, ','); getline(ss, phone, ','); getline(ss, email, ',');
        g_clients.push_back(new Client(stoi(id), name.c_str(), phone.c_str(), email.c_str()));
    }
    ifstream fm("backups/masters.csv");
    while (getline(fm, line)) {
        if (line.empty()) continue;
        stringstream ss(line); string id, name, phone, email, salary, spec, lvl;
        getline(ss, id, ','); getline(ss, name, ','); getline(ss, phone, ','); getline(ss, email, ',');
        getline(ss, salary, ','); getline(ss, spec, ','); getline(ss, lvl, ',');
        g_masters.push_back(new Master(stoi(id), name.c_str(), phone.c_str(), email.c_str(), Money(stod(salary)), spec.c_str(), stoi(lvl)));
    }
    ifstream fa("backups/admins.csv");
    while (getline(fa, line)) {
        if (line.empty()) continue;
        stringstream ss(line); string id, name, phone, email, salary, access;
        getline(ss, id, ','); getline(ss, name, ','); getline(ss, phone, ','); getline(ss, email, ',');
        getline(ss, salary, ','); getline(ss, access, ',');
        g_admins.push_back(new Administrator(stoi(id), name.c_str(), phone.c_str(), email.c_str(), Money(stod(salary)), stoi(access)));
    }
    ifstream fw("backups/warehouse.csv");
    while (getline(fw, line)) {
        if (line.empty()) continue;
        stringstream ss(line); string type, id, name, price, qty;
        getline(ss, type, ','); getline(ss, id, ','); getline(ss, name, ','); getline(ss, price, ','); getline(ss, qty, ',');
        if (stoi(type) == 1) g_wh->addProduct(new Consumable(stoi(id), name.c_str(), Money(stod(price)), stoi(qty), 5));
        else g_wh->addProduct(new RetailProduct(stoi(id), name.c_str(), Money(stod(price)), stoi(qty), "Brand", 1.5));
    }
    ifstream fs("backups/schedule.csv");
    while (getline(fs, line)) {
        if (line.empty()) continue;
        stringstream ss(line); string idStr, yStr, mStr, dStr, hStr, miStr, cidStr, midStr, srvName, statusStr;
        getline(ss, idStr, ','); getline(ss, yStr, ','); getline(ss, mStr, ','); getline(ss, dStr, ',');
        getline(ss, hStr, ','); getline(ss, miStr, ','); getline(ss, cidStr, ','); getline(ss, midStr, ',');
        getline(ss, srvName, ','); getline(ss, statusStr, ',');
        
        Client* c = nullptr; Master* m = nullptr;
        for (int i = 0; i < g_clients.size(); ++i) if (g_clients.at(i)->getId() == stoi(cidStr)) c = g_clients.at(i);
        for (int i = 0; i < g_masters.size(); ++i) if (g_masters.at(i)->getId() == stoi(midStr)) m = g_masters.at(i);
        
        Service srv(srvName.c_str(), Money(0));
        for (int i = 0; i < g_services.size(); ++i) if (string(g_services.at(i).getName()) == srvName) srv = g_services.at(i);
        
        if (c && m) {
            Appointment a(stoi(idStr), c, m, srv, DateTime(stoi(yStr), stoi(mStr), stoi(dStr), stoi(hStr), stoi(miStr)), DateTime(stoi(yStr), stoi(mStr), stoi(dStr), stoi(hStr)+1, stoi(miStr)));
            a.setStatus((Status)stoi(statusStr));
            g_schedule->addAppointment(a);
        }
    }
}

static wstring g_inputText;
static bool g_inputDone;
LRESULT CALLBACK InputWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    static HWND hEdit;
    switch (msg) {
        case WM_CREATE:
            CreateWindowW(L"STATIC", L"Введите данные:", WS_VISIBLE | WS_CHILD, 10, 10, 300, 20, hwnd, NULL, NULL, NULL);
            hEdit = CreateWindowW(L"EDIT", L"", WS_VISIBLE | WS_CHILD | WS_BORDER | ES_AUTOHSCROLL, 10, 35, 300, 25, hwnd, NULL, NULL, NULL);
            CreateWindowW(L"BUTTON", L"OK", WS_VISIBLE | WS_CHILD | BS_DEFPUSHBUTTON, 100, 70, 100, 30, hwnd, (HMENU)1, NULL, NULL);
            SetFocus(hEdit); break;
        case WM_COMMAND:
            if (LOWORD(wParam) == 1) {
                wchar_t buf[256]; GetWindowTextW(hEdit, buf, 256);
                g_inputText = buf; g_inputDone = true; DestroyWindow(hwnd);
            } break;
        case WM_CLOSE: g_inputDone = true; DestroyWindow(hwnd); break;
        default: return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
    return 0;
}

wstring Prompt(HWND parent, const wstring& title, const wstring& defaultText = L"") {
    g_inputText = defaultText; g_inputDone = false;
    WNDCLASSW wc = {0}; wc.lpfnWndProc = InputWndProc; wc.hInstance = GetModuleHandle(NULL);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); wc.lpszClassName = L"InputBoxClass";
    RegisterClassW(&wc);
    HWND hwnd = CreateWindowExW(WS_EX_DLGMODALFRAME, L"InputBoxClass", title.c_str(),
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT, 340, 140, parent, NULL, GetModuleHandle(NULL), NULL);
    RECT rc, rcParent; GetWindowRect(hwnd, &rc); GetWindowRect(parent, &rcParent);
    int x = rcParent.left + (rcParent.right - rcParent.left - (rc.right - rc.left)) / 2;
    int y = rcParent.top + (rcParent.bottom - rcParent.top - (rc.bottom - rc.top)) / 2;
    SetWindowPos(hwnd, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    ShowWindow(hwnd, SW_SHOW); UpdateWindow(hwnd);
    MSG msg; while (!g_inputDone && GetMessageW(&msg, NULL, 0, 0)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    return g_inputText;
}

wstring getClientsTable() {
    wstringstream wss;
    wss << L"=== КЛИЕНТЫ ===\r\n" << left << setw(5) << L"ID" << setw(20) << L"Имя" << setw(20) << L"Телефон" << L"\r\n" << wstring(45, L'-') << L"\r\n";
    for (int i = 0; i < g_clients.size(); ++i) {
        Client* c = g_clients.at(i);
        wss << left << setw(5) << c->getId() << setw(20) << utf8_to_utf16(c->getFullName()) << setw(20) << utf8_to_utf16(c->getPhone()) << L"\r\n";
    }
    return wss.str();
}

wstring getMastersTable() {
    wstringstream wss;
    wss << L"=== МАСТЕРА ===\r\n" << left << setw(5) << L"ID" << setw(20) << L"Имя" << setw(10) << L"Уровень" << setw(15) << L"Оклад" << L"\r\n" << wstring(50, L'-') << L"\r\n";
    for (int i = 0; i < g_masters.size(); ++i) {
        Master* m = g_masters.at(i);
        wss << left << setw(5) << m->getId() << setw(20) << utf8_to_utf16(m->getFullName()) << setw(10) << m->getLevel() << setw(15) << (m->getSalary().getKopecks() / 100.0) << L"\r\n";
    }
    return wss.str();
}

wstring getAdminsTable() {
    wstringstream wss;
    wss << L"=== АДМИНИСТРАТОРЫ ===\r\n" << left << setw(5) << L"ID" << setw(20) << L"Имя" << setw(15) << L"Доступ" << L"\r\n" << wstring(40, L'-') << L"\r\n";
    for (int i = 0; i < g_admins.size(); ++i) {
        Administrator* a = g_admins.at(i);
        wss << left << setw(5) << a->getId() << setw(20) << utf8_to_utf16(a->getFullName()) << setw(15) << a->getAccessLevel() << L"\r\n";
    }
    return wss.str();
}

wstring getWarehouseTable() {
    wstringstream wss;
    wss << L"=== СКЛАД ===\r\n" << left << setw(5) << L"ID" << setw(25) << L"Название" << setw(20) << L"Категория" << setw(10) << L"Кол-во" << setw(15) << L"Цена" << L"\r\n" << wstring(75, L'-') << L"\r\n";
    for (int i = 0; i < g_wh->getCount(); ++i) {
        Product* p = g_wh->getProduct(i);
        wss << left << setw(5) << p->getId() << setw(25) << utf8_to_utf16(p->getName()) << setw(20) << utf8_to_utf16(p->getCategory()) << setw(10) << p->getQuantity() << setw(15) << (p->getPrice().getKopecks() / 100.0) << L"\r\n";
    }
    return wss.str();
}

wstring getScheduleTable() {
    wstringstream wss;
    wss << L"=== РАСПИСАНИЕ ===\r\n" << left << setw(5) << L"ID" << setw(20) << L"Время" << setw(20) << L"Клиент" << setw(20) << L"Мастер" << setw(20) << L"Услуга" << L"\r\n" << wstring(85, L'-') << L"\r\n";
    for (int i = 0; i < g_schedule->getCount(); ++i) {
        Appointment* a = g_schedule->getAppointment(i);
        stringstream timeSs; timeSs << a->getStart();
        wstring status = (a->getStatus() == PLANNED) ? L"План" : (a->getStatus() == COMPLETED ? L"Готово" : L"Отмена");
        wss << left << setw(5) << a->getId() << setw(20) << utf8_to_utf16(timeSs.str()) << setw(20) << utf8_to_utf16(a->getClient()->getFullName())
            << setw(20) << utf8_to_utf16(a->getMaster()->getFullName()) << setw(20) << utf8_to_utf16(a->getService().getName()) << L" " << status << L"\r\n";
    }
    return wss.str();
}

void SwitchTab(int tabId) {
    for (int i = 0; i < 6; ++i) ShowWindow(hSubBtns[i], SW_HIDE);
    if (tabId == ID_MAIN_ACCOUNTS) {
        SetWindowTextW(hSubBtns[0], L"Клиенты"); ShowWindow(hSubBtns[0], SW_SHOW);
        SetWindowTextW(hSubBtns[1], L"Мастера"); ShowWindow(hSubBtns[1], SW_SHOW);
        SetWindowTextW(hSubBtns[2], L"Админы"); ShowWindow(hSubBtns[2], SW_SHOW);
        SetWindowTextW(hSubBtns[3], L"Добавить"); ShowWindow(hSubBtns[3], SW_SHOW);
        SetWindowTextW(hSubBtns[4], L"Редактировать"); ShowWindow(hSubBtns[4], SW_SHOW);
        SetWindowTextW(hSubBtns[5], L"Удалить"); ShowWindow(hSubBtns[5], SW_SHOW);
    }
    else if (tabId == ID_MAIN_WAREHOUSE) {
        SetWindowTextW(hSubBtns[0], L"Показать"); ShowWindow(hSubBtns[0], SW_SHOW);
        SetWindowTextW(hSubBtns[1], L"Добавить"); ShowWindow(hSubBtns[1], SW_SHOW);
        SetWindowTextW(hSubBtns[2], L"Редактировать"); ShowWindow(hSubBtns[2], SW_SHOW);
        SetWindowTextW(hSubBtns[3], L"Удалить"); ShowWindow(hSubBtns[3], SW_SHOW);
        SetWindowTextW(hSubBtns[4], L"Экспорт CSV"); ShowWindow(hSubBtns[4], SW_SHOW);
    }
    else if (tabId == ID_MAIN_SCHEDULE) {
        SetWindowTextW(hSubBtns[0], L"Показать"); ShowWindow(hSubBtns[0], SW_SHOW);
        SetWindowTextW(hSubBtns[1], L"Создать"); ShowWindow(hSubBtns[1], SW_SHOW);
        SetWindowTextW(hSubBtns[2], L"Завершить"); ShowWindow(hSubBtns[2], SW_SHOW);
        SetWindowTextW(hSubBtns[3], L"Удалить"); ShowWindow(hSubBtns[3], SW_SHOW);
    }
    else if (tabId == ID_MAIN_CONFIG) {
        SetWindowTextW(hSubBtns[0], L"Показать конфиг"); ShowWindow(hSubBtns[0], SW_SHOW);
        SetWindowTextW(hSubBtns[1], L"Рассчитать ЗП"); ShowWindow(hSubBtns[1], SW_SHOW);
    }
    SetWindowTextW(hOutput, L"Выберите действие в меню сверху...");
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    static int currentTab = ID_MAIN_ACCOUNTS;

    switch (msg) {
        case WM_CREATE: {
            const wchar_t* mainNames[] = { L"Аккаунты", L"Склад", L"Расписание", L"Конфигурация", L"Выход" };
            for (int i = 0; i < 5; ++i) {
                hMainBtns[i] = CreateWindowW(L"BUTTON", mainNames[i], WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON, 10, 10 + i * 45, 150, 35, hwnd, (HMENU)(INT_PTR)(ID_MAIN_ACCOUNTS + i), NULL, NULL);
            }
            for (int i = 0; i < 6; ++i) {
                hSubBtns[i] = CreateWindowW(L"BUTTON", L"", WS_CHILD | BS_PUSHBUTTON, 170 + i * 130, 10, 120, 35, hwnd, (HMENU)(INT_PTR)(ID_SUB_1 + i), NULL, NULL);
            }
            hOutput = CreateWindowW(L"EDIT", L"", WS_VISIBLE | WS_CHILD | WS_BORDER | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_AUTOHSCROLL, 170, 60, 800, 600, hwnd, NULL, NULL, NULL);
            HFONT hFont = CreateFontW(16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, FIXED_PITCH | FF_MODERN, L"Courier New");
            SendMessageW(hOutput, WM_SETFONT, (WPARAM)hFont, TRUE);
            for (int i = 0; i < 5; ++i) SendMessageW(hMainBtns[i], WM_SETFONT, (WPARAM)hFont, TRUE);
            for (int i = 0; i < 6; ++i) SendMessageW(hSubBtns[i], WM_SETFONT, (WPARAM)hFont, TRUE);
            SwitchTab(currentTab); break;
        }
        case WM_SIZE: {
            int w = LOWORD(lParam); int h = HIWORD(lParam);
            if (hOutput) MoveWindow(hOutput, 170, 60, w - 190, h - 80, TRUE);
            break;
        }
        case WM_COMMAND: {
            int id = LOWORD(wParam);
            wstring resultText = L"";

            if (id >= ID_MAIN_ACCOUNTS && id <= ID_MAIN_CONFIG) { currentTab = id; SwitchTab(currentTab); return 0; }
            if (id == ID_MAIN_EXIT) { DestroyWindow(hwnd); return 0; }

            if (currentTab == ID_MAIN_ACCOUNTS) {
                if (id == ID_SUB_1) resultText = getClientsTable();
                else if (id == ID_SUB_2) resultText = getMastersTable();
                else if (id == ID_SUB_3) resultText = getAdminsTable();
                else if (id == ID_SUB_4) {
                    wstring type = Prompt(hwnd, L"Кого добавить? (1-Клиент, 2-Мастер, 3-Админ):", L"1");
                    if (type == L"1") {
                        wstring name = Prompt(hwnd, L"ФИО клиента:", L"Иван");
                        wstring phone = Prompt(hwnd, L"Телефон:", L"+7-900-000-00-00");
                        g_clients.push_back(new Client(g_clients.size()+1, utf16_to_utf8(name).c_str(), utf16_to_utf8(phone).c_str(), "mail"));
                        saveAll(); resultText = L"Клиент добавлен.";
                    } else if (type == L"2") {
                        wstring name = Prompt(hwnd, L"ФИО мастера:", L"Анна");
                        wstring phone = Prompt(hwnd, L"Телефон:", L"+7-900-000-00-00");
                        wstring lvlStr = Prompt(hwnd, L"Уровень (1-5):", L"1");
                        g_masters.push_back(new Master(g_masters.size()+50, utf16_to_utf8(name).c_str(), utf16_to_utf8(phone).c_str(), "mail", Money(0), "Спец", stoi(lvlStr)));
                        saveAll(); resultText = L"Мастер добавлен.";
                    } else if (type == L"3") {
                        wstring name = Prompt(hwnd, L"ФИО админа:", L"Ольга");
                        wstring phone = Prompt(hwnd, L"Телефон:", L"+7-900-000-00-00");
                        g_admins.push_back(new Administrator(g_admins.size()+100, utf16_to_utf8(name).c_str(), utf16_to_utf8(phone).c_str(), "mail", Money(0), 5));
                        saveAll(); resultText = L"Админ добавлен.";
                    }
                }
                else if (id == ID_SUB_5) {
                    wstring type = Prompt(hwnd, L"Кого редактировать? (1-Клиент, 2-Мастер):", L"1");
                    if (type == L"1") {
                        wstring idStr = Prompt(hwnd, L"ID клиента:", L"1");
                        wstring newName = Prompt(hwnd, L"Новое имя:", L"Новое Имя");
                        for(int i=0; i<g_clients.size(); i++) if(g_clients.at(i)->getId() == stoi(idStr)) { g_clients.at(i)->setFullName(utf16_to_utf8(newName).c_str()); saveAll(); }
                        resultText = L"Клиент обновлен.";
                    } else if (type == L"2") {
                        wstring idStr = Prompt(hwnd, L"ID мастера:", L"50");
                        wstring newName = Prompt(hwnd, L"Новое имя:", L"Новое Имя");
                        wstring newLvl = Prompt(hwnd, L"Новый уровень:", L"2");
                        for(int i=0; i<g_masters.size(); i++) if(g_masters.at(i)->getId() == stoi(idStr)) { g_masters.at(i)->setFullName(utf16_to_utf8(newName).c_str()); g_masters.at(i)->setLevel(stoi(newLvl)); saveAll(); }
                        resultText = L"Мастер обновлен.";
                    }
                }
                else if (id == ID_SUB_6) {
                    wstring type = Prompt(hwnd, L"Кого удалить? (1-Клиент, 2-Мастер, 3-Админ):", L"1");
                    wstring idStr = Prompt(hwnd, L"Введите ID для удаления:", L"1");
                    int targetId = stoi(idStr);
                    if (type == L"1") { for(int i=0; i<g_clients.size(); i++) if(g_clients.at(i)->getId()==targetId) { delete g_clients.at(i); g_clients.removeAt(i); saveAll(); break; } resultText = L"Клиент удален."; }
                    else if (type == L"2") { for(int i=0; i<g_masters.size(); i++) if(g_masters.at(i)->getId()==targetId) { delete g_masters.at(i); g_masters.removeAt(i); saveAll(); break; } resultText = L"Мастер удален."; }
                    else if (type == L"3") { for(int i=0; i<g_admins.size(); i++) if(g_admins.at(i)->getId()==targetId) { delete g_admins.at(i); g_admins.removeAt(i); saveAll(); break; } resultText = L"Админ удален."; }
                }
            }
            else if (currentTab == ID_MAIN_WAREHOUSE) {
                if (id == ID_SUB_1) resultText = getWarehouseTable();
                else if (id == ID_SUB_2) {
                    wstring name = Prompt(hwnd, L"Название товара:", L"Товар");
                    wstring priceStr = Prompt(hwnd, L"Цена:", L"100");
                    wstring qtyStr = Prompt(hwnd, L"Кол-во:", L"10");
                    g_wh->addProduct(new Consumable(g_wh->getCount()+1, utf16_to_utf8(name).c_str(), Money(stod(priceStr)), stoi(qtyStr), 2));
                    saveAll(); resultText = L"Товар добавлен.";
                }
                else if (id == ID_SUB_3) {
                    wstring idStr = Prompt(hwnd, L"ID товара:", L"1");
                    wstring newName = Prompt(hwnd, L"Новое название:", L"Новое");
                    wstring newPrice = Prompt(hwnd, L"Новая цена:", L"200");
                    Product* p = g_wh->findById(stoi(idStr));
                    if (p) { p->setName(utf16_to_utf8(newName).c_str()); p->setPrice(Money(stod(newPrice))); saveAll(); resultText = L"Товар обновлен."; }
                }
                else if (id == ID_SUB_4) resultText = L"Удаление товара недоступно.";
                else if (id == ID_SUB_5) { saveAll(); MessageBoxW(NULL, L"Склад сохранен.", L"OK", MB_OK); }
            }
            else if (currentTab == ID_MAIN_SCHEDULE) {
                if (id == ID_SUB_1) resultText = getScheduleTable();
                else if (id == ID_SUB_2) {
                    if (g_clients.size() == 0 || g_masters.size() == 0 || g_services.size() == 0) resultText = L"Нужны клиенты, мастера и услуги.";
                    else {
                        wstringstream info;
                        info << L"Клиенты:\r\n";
                        for(int i=0; i<g_clients.size(); i++) info << g_clients.at(i)->getId() << L" - " << utf8_to_utf16(g_clients.at(i)->getFullName()) << L"\r\n";
                        info << L"Мастера:\r\n";
                        for(int i=0; i<g_masters.size(); i++) info << g_masters.at(i)->getId() << L" - " << utf8_to_utf16(g_masters.at(i)->getFullName()) << L"\r\n";
                        info << L"Услуги:\r\n";
                        for(int i=0; i<g_services.size(); i++) info << utf8_to_utf16(g_services.at(i).getName()) << L" - " << (g_services.at(i).getPrice().getKopecks()/100.0) << L"\r\n";
                        SetWindowTextW(hOutput, info.str().c_str());

                        wstring cidStr = Prompt(hwnd, L"ID клиента:", L"1");
                        wstring midStr = Prompt(hwnd, L"ID мастера:", L"50");
                        wstring srvName = Prompt(hwnd, L"Название услуги:", L"Стрижка");
                        wstring timeStr = Prompt(hwnd, L"Время (ГГГГ ММ ДД ЧЧ ММ):", L"2026 12 01 12 00");

                        Client* c = nullptr; Master* m = nullptr; Service srv; bool srvFound = false;
                        for(int i=0; i<g_clients.size(); i++) if(g_clients.at(i)->getId() == stoi(cidStr)) c = g_clients.at(i);
                        for(int i=0; i<g_masters.size(); i++) if(g_masters.at(i)->getId() == stoi(midStr)) m = g_masters.at(i);
                        for(int i=0; i<g_services.size(); i++) if(string(g_services.at(i).getName()) == utf16_to_utf8(srvName)) { srv = g_services.at(i); srvFound = true; }

                        if (c && m && srvFound) {
                            int y, mo, d, h, mi;
                            stringstream(utf16_to_utf8(timeStr)) >> y >> mo >> d >> h >> mi;
                            DateTime start(y, mo, d, h, mi);
                            if (g_schedule->book(c, m, srv, start, start + 60)) { saveAll(); resultText = L"Запись создана."; }
                            else resultText = L"Слот занят.";
                        } else resultText = L"Ошибка: неверные ID или услуга.";
                    }
                }
                else if (id == ID_SUB_3) {
                    wstring idStr = Prompt(hwnd, L"ID записи для завершения:", L"1");
                    for (int i = 0; i < g_schedule->getCount(); ++i) {
                        if (g_schedule->getAppointment(i)->getId() == stoi(idStr)) {
                            if (g_schedule->getAppointment(i)->complete(*g_wh)) { saveAll(); resultText = L"Запись выполнена."; }
                            else resultText = L"Не хватает расходников.";
                        }
                    }
                }
                else if (id == ID_SUB_4) {
                    wstring idStr = Prompt(hwnd, L"ID записи для отмены:", L"1");
                    for (int i = 0; i < g_schedule->getCount(); ++i) {
                        if (g_schedule->getAppointment(i)->getId() == stoi(idStr)) {
                            g_schedule->getAppointment(i)->cancel(); saveAll(); resultText = L"Запись отменена.";
                        }
                    }
                }
            }
            else if (currentTab == ID_MAIN_CONFIG) {
                if (id == ID_SUB_1) resultText = L"=== ТЕКУЩИЙ КОНФИГ ===\r\nПроцент: 30%\r\nСтавки: 50000, 70000, 100000";
                else if (id == ID_SUB_2) resultText = L"Расчет ЗП в разработке.";
            }

            if (!resultText.empty()) SetWindowTextW(hOutput, resultText.c_str());
            break;
        }
        case WM_DESTROY: PostQuitMessage(0); break;
        default: return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
    return 0;
}

int main() {
    system("chcp 65001 > nul");
    system("if not exist backups mkdir backups");

    g_wh = new Warehouse();
    g_schedule = new Schedule();

    loadPrice();
    loadAll();

    HINSTANCE hInstance = GetModuleHandle(NULL);
    WNDCLASSW wc = {0}; wc.lpfnWndProc = WndProc; wc.hInstance = hInstance; wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); wc.lpszClassName = L"OOPApp";
    RegisterClassW(&wc);

    RECT dr; SystemParametersInfoW(SPI_GETWORKAREA, 0, &dr, 0);
    HWND hwnd = CreateWindowW(L"OOPApp", L"Система учёта записей", WS_POPUP | WS_MAXIMIZEBOX | WS_MINIMIZEBOX | WS_SYSMENU | WS_CAPTION,
        0, 0, dr.right - dr.left, dr.bottom - dr.top, NULL, NULL, hInstance, NULL);

    ShowWindow(hwnd, SW_SHOWMAXIMIZED); UpdateWindow(hwnd);
    MSG msg; while (GetMessageW(&msg, NULL, 0, 0)) { TranslateMessage(&msg); DispatchMessageW(&msg); }

    return 0;
}