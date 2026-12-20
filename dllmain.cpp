#include <windows.h>
#include <d3d9.h>
#include <psapi.h>
#include <cmath>
#include <cstdio>
#include <cstring>

#pragma comment(lib, "d3d9.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "psapi.lib")

// ==========================================
// 1. STATUS CHEAT & KONFIGURASI
// ==========================================
bool bShowMenu     = true;
bool bGodMode      = false;
bool bInfAmmo      = false;
bool bInfStamina   = false;
bool bNoFilter     = false;
bool bAlwaysShadow = false;
bool bDisableAI    = false;
bool bFirstPerson  = false;
bool bSuperSpeed   = false;

int cfgToggleKey = VK_F1;
int cfgPosX      = 25;
int cfgPosY      = 25;
int cfgWidth     = 430;
int cfgHeight    = 475;
int selectedIdx  = 0;
const int totalItems = 8;

// Weapon Selector State (ID internal standar Manhunt 2 PC)
struct WeaponEntry {
    const wchar_t* name;
    int id;
};

WeaponEntry weaponList[] = {
    { L"GLASS SHARD",   1 },
    { L"PLASTIC BAG",   2 },
    { L"CROWBAR",       3 },
    { L"BASEBALL BAT",  4 },
    { L"SYRINGE",       5 },
    { L"MACHETE",       6 },
    { L"CHAINSAW",      7 },
    { L"GLOCK 17",      8 },
    { L"DESERT EAGLE",  9 },
    { L"SHOTGUN",      10 },
    { L"ASSAULT RIFLE",11 },
    { L"SNIPER RIFLE", 12 }
};
const int totalWeapons = sizeof(weaponList) / sizeof(weaponList[0]);
int selectedWeaponIdx = 0;

// Alamat hasil scan / static Manhunt 2 PC (Retail Uncut / OldGamesDownload)
uintptr_t addrGodMode      = 0x0;
uintptr_t addrInfAmmo      = 0x0;
uintptr_t addrInfStamina   = 0x0;
uintptr_t addrNoFilter     = 0x0;
uintptr_t addrAlwaysShadow = 0x0;
uintptr_t addrDisableAI    = 0x0;
uintptr_t addrFirstPerson  = 0x0;
uintptr_t addrSpawnWeapon  = 0x0;

// Buffer backup instruksi asli
BYTE origGodMode[8]      = { 0 }; bool patchedGodMode      = false;
BYTE origInfAmmo[8]      = { 0 }; bool patchedInfAmmo      = false;
BYTE origInfStamina[8]   = { 0 }; bool patchedInfStamina   = false;
BYTE origNoFilter[8]     = { 0 }; bool patchedNoFilter     = false;
BYTE origAlwaysShadow[8] = { 0 }; bool patchedAlwaysShadow = false;
BYTE origDisableAI[8]    = { 0 }; bool patchedDisableAI    = false;

struct CheatItem {
    const wchar_t* name;
    bool* active;
    uintptr_t* addrPtr;
    bool isWeaponSelector;
};

CheatItem items[totalItems] = {
    { L"GOD MODE // IMMORTAL",     &bGodMode,      &addrGodMode,      false },
    { L"INFINITE AMMO // VOID",    &bInfAmmo,      &addrInfAmmo,      false },
    { L"INFINITE STAMINA // RUSH", &bInfStamina,   &addrInfStamina,   false },
    { L"NO FILTER // UNCENSORED",  &bNoFilter,     &addrNoFilter,     false },
    { L"ALWAYS SHADOW // UNSEEN",  &bAlwaysShadow, &addrAlwaysShadow, false },
    { L"DISABLE AI // FREEZE",     &bDisableAI,    &addrDisableAI,    false },
    { L"FIRST PERSON // EYE",      &bFirstPerson,  &addrFirstPerson,  false },
    { L"WEAPON SPAWNER // ARSENAL",nullptr,        &addrSpawnWeapon,  true  }
};

struct Vertex2D {
    float x, y, z, rhw;
    D3DCOLOR color;
};
#define D3DFVF_VERTEX2D (D3DFVF_XYZRHW | D3DFVF_DIFFUSE)

// ==========================================
// 2. LOGGING & MULTI-PATTERN AOB SCANNER
// ==========================================
void WriteLog(const char* msg) {
    FILE* f = nullptr;
    fopen_s(&f, "MH2Debuggothik_v0.01.log", "a");
    if (f) {
        fprintf(f, "[MH2Debuggothik_v0.01] %s\n", msg);
        fclose(f);
    }
}

bool IsValidAddress(uintptr_t addr) {
    if (addr < 0x00400000 || addr > 0x7FFE0000) return false;
    MEMORY_BASIC_INFORMATION mbi;
    if (VirtualQuery((LPCVOID)addr, &mbi, sizeof(mbi)) == 0) return false;
    return (mbi.State == MEM_COMMIT) && !(mbi.Protect & PAGE_NOACCESS) && !(mbi.Protect & PAGE_GUARD);
}

uintptr_t FindPattern(const char* pattern, const char* mask) {
    MODULEINFO modInfo = { 0 };
    HMODULE hMod = GetModuleHandleA(NULL);
    if (!hMod || !GetModuleInformation(GetCurrentProcess(), hMod, &modInfo, sizeof(MODULEINFO))) {
        return 0;
    }

    uintptr_t base = (uintptr_t)modInfo.lpBaseOfDll;
    size_t size = (size_t)modInfo.SizeOfImage;
    size_t len = strlen(mask);

    for (size_t i = 0; i < size - len; i++) {
        bool ok = true;
        for (size_t j = 0; j < len; j++) {
            if (mask[j] != '?' && pattern[j] != *(char*)(base + i + j)) {
                ok = false;
                break;
            }
        }
        if (ok) return base + i;
    }
    return 0;
}

void ScanAllCheats() {
    char buf[128];

    // 1. Infinite Ammo (beberapa pola pengurangan peluru di Manhunt2.exe)
    addrInfAmmo = FindPattern("\xFF\x49\x00\x8B\x41\x00\x85\xC0", "xx?xx?xx");
    if (!addrInfAmmo) addrInfAmmo = FindPattern("\x83\x68\x00\x01\x8B\x40", "xx?xxx");
    if (!addrInfAmmo) addrInfAmmo = FindPattern("\xFF\x4E\x00\x79\x00\xC7\x46", "xx?x?xx");
    if (!addrInfAmmo) addrInfAmmo = FindPattern("\xFF\x8E\x00\x00\x00\x00\x8B\x8E", "xx????xx");
    sprintf_s(buf, "Scan InfAmmo: 0x%X", (unsigned int)addrInfAmmo);
    WriteLog(buf);

    // 2. God Mode (pola penulisan health float)
    addrGodMode = FindPattern("\xD9\x9E\x00\x00\x00\x00\x8B\x46\x00\x5E", "xx????xx?x");
    if (!addrGodMode) addrGodMode = FindPattern("\xD9\x9E\x00\x00\x00\x00\xD9\x86\x00\x00\x00\x00\xD8\x1D", "xx????xx????xx");
    if (!addrGodMode) addrGodMode = FindPattern("\xD9\x99\x00\x00\x00\x00\xD9\x81\x00\x00\x00\x00\xD8\x1D", "xx????xx????xx");
    sprintf_s(buf, "Scan GodMode: 0x%X", (unsigned int)addrGodMode);
    WriteLog(buf);

    // 3. Infinite Stamina (pola penulisan stamina float saat lari)
    addrInfStamina = FindPattern("\xD9\x9F\x00\x00\x00\x00\x80\xBF", "xx????xx");
    if (!addrInfStamina) addrInfStamina = FindPattern("\xD9\x9E\x00\x00\x00\x00\xD9\xEE\xD9\x86", "xx????xxxx");
    if (!addrInfStamina) addrInfStamina = FindPattern("\xD9\x9E\x00\x00\x00\x00\x8B\x86\x00\x00\x00\x00\x85\xC0\x74", "xx????xx????xxx");
    sprintf_s(buf, "Scan InfStamina: 0x%X", (unsigned int)addrInfStamina);
    WriteLog(buf);

    // 4. No Execution Filter (pola panggilan render noise / red filter saat eksekusi)
    addrNoFilter = FindPattern("\xE8\x00\x00\x00\x00\x83\xC4\x04\x84\xC0\x74", "x????xxxxxx");
    if (!addrNoFilter) addrNoFilter = FindPattern("\x80\x3D\x00\x00\x00\x00\x00\x74\x00\x6A\x01\xE8", "xx?????x?xxx");
    if (!addrNoFilter) addrNoFilter = FindPattern("\x80\xB9\x00\x00\x00\x00\x00\x74\x00\x6A\x00\x6A\x01", "xx?????x?x?xx");
    sprintf_s(buf, "Scan NoFilter: 0x%X", (unsigned int)addrNoFilter);
    WriteLog(buf);

    // 5. Always Shadow
    addrAlwaysShadow = FindPattern("\x88\x86\x00\x00\x00\x00\x8B\x8E\x00\x00\x00\x00\x85\xC9", "xx????xx????xx");
    sprintf_s(buf, "Scan AlwaysShadow: 0x%X", (unsigned int)addrAlwaysShadow);
    WriteLog(buf);

    // 6. Disable AI
    addrDisableAI = FindPattern("\x80\xB9\x00\x00\x00\x00\x00\x74\x00\xE8\x00\x00\x00\x00\x8B", "xx?????x?x????x");
    sprintf_s(buf, "Scan DisableAI: 0x%X", (unsigned int)addrDisableAI);
    WriteLog(buf);

    // 7. First Person Mode (flag kamera orang pertama bawaan Manhunt 2 PC)
    addrFirstPerson = FindPattern("\x80\x3D\x00\x00\x00\x00\x00\x74\x00\xD9\x05", "xx?????x?xx");
    sprintf_s(buf, "Scan FirstPerson: 0x%X", (unsigned int)addrFirstPerson);
    WriteLog(buf);

    // 8. Weapon Spawner
    addrSpawnWeapon = FindPattern("\x55\x8B\xEC\x83\xEC\x00\x53\x56\x8B\xF1\x8B\x45\x08", "xxxxx?xxxxxxx");
    sprintf_s(buf, "Scan SpawnWeapon: 0x%X", (unsigned int)addrSpawnWeapon);
    WriteLog(buf);
}

void TriggerSpawnWeapon(int weaponId) {
    char logMsg[64];
    sprintf_s(logMsg, "Invoke Spawn Weapon ID: %d", weaponId);
    WriteLog(logMsg);

    if (!IsValidAddress(addrSpawnWeapon)) return;
    typedef void(__cdecl* GiveWeaponFn)(int);
    GiveWeaponFn fn = (GiveWeaponFn)addrSpawnWeapon;
    __try {
        fn(weaponId);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        WriteLog("Exception saat memanggil GiveWeapon.");
    }
}

void PatchNop(uintptr_t addr, BYTE* backup, bool& state, size_t len, bool enable) {
    if (!IsValidAddress(addr)) return;
    DWORD old;
    if (enable && !state) {
        if (VirtualProtect((void*)addr, len, PAGE_EXECUTE_READWRITE, &old)) {
            memcpy(backup, (void*)addr, len);
            memset((void*)addr, 0x90, len);
            VirtualProtect((void*)addr, len, old, &old);
            state = true;
        }
    } else if (!enable && state) {
        if (VirtualProtect((void*)addr, len, PAGE_EXECUTE_READWRITE, &old)) {
            memcpy((void*)addr, backup, len);
            VirtualProtect((void*)addr, len, old, &old);
            state = false;
        }
    }
}

void SafeWriteByte(uintptr_t addr, BYTE val) {
    if (!IsValidAddress(addr)) return;
    DWORD old;
    if (VirtualProtect((void*)addr, 1, PAGE_EXECUTE_READWRITE, &old)) {
        *(BYTE*)addr = val;
        VirtualProtect((void*)addr, 1, old, &old);
    }
}

// ==========================================
// 3. UI DESIGN: CRIMSON GRIMOIRE + WEAPON ARSENAL
// ==========================================
void DrawBox(LPDIRECT3DDEVICE9 dev, int x, int y, int w, int h, D3DCOLOR col) {
    D3DRECT r = { x, y, x + w, y + h };
    dev->Clear(1, &r, D3DCLEAR_TARGET, col, 0.0f, 0);
}

void DrawBorder(LPDIRECT3DDEVICE9 dev, int x, int y, int w, int h, D3DCOLOR col) {
    DrawBox(dev, x, y, w, 1, col);
    DrawBox(dev, x, y + h - 1, w, 1, col);
    DrawBox(dev, x, y, 1, h, col);
    DrawBox(dev, x + w - 1, y, 1, h, col);
}

void DrawLine(LPDIRECT3DDEVICE9 dev, float x1, float y1, float x2, float y2, D3DCOLOR col) {
    Vertex2D v[2] = {
        { x1, y1, 0.0f, 1.0f, col },
        { x2, y2, 0.0f, 1.0f, col }
    };
    dev->SetFVF(D3DFVF_VERTEX2D);
    dev->SetTexture(0, nullptr);
    dev->DrawPrimitiveUP(D3DPT_LINELIST, 1, v, sizeof(Vertex2D));
}

void DrawOccultPentagram(LPDIRECT3DDEVICE9 dev, float cx, float cy, float radius, float angleOffset, D3DCOLOR col) {
    const float PI = 3.14159265f;
    const int segs = 28;
    for (int i = 0; i < segs; i++) {
        float a1 = angleOffset + (2.0f * PI * i) / segs;
        float a2 = angleOffset + (2.0f * PI * (i + 1)) / segs;
        DrawLine(dev, cx + cosf(a1) * radius, cy + sinf(a1) * radius,
                      cx + cosf(a2) * radius, cy + sinf(a2) * radius, col);
    }
    float px[5], py[5];
    for (int i = 0; i < 5; i++) {
        float a = angleOffset + (PI / 2.0f) + (2.0f * PI * i) / 5.0f;
        px[i] = cx + cosf(a) * radius;
        py[i] = cy + sinf(a) * radius;
    }
    int order[6] = { 0, 2, 4, 1, 3, 0 };
    for (int i = 0; i < 5; i++) {
        DrawLine(dev, px[order[i]], py[order[i]], px[order[i + 1]], py[order[i + 1]], col);
    }
}

void DrawBloodDrop(LPDIRECT3DDEVICE9 dev, int x, int y, D3DCOLOR col) {
    DrawBox(dev, x + 5, y,      2, 2, col);
    DrawBox(dev, x + 4, y + 2,  4, 3, col);
    DrawBox(dev, x + 3, y + 5,  6, 3, col);
    DrawBox(dev, x + 2, y + 8,  8, 3, col);
    DrawBox(dev, x + 3, y + 11, 6, 2, col);
}

void DrawGothicCorners(LPDIRECT3DDEVICE9 dev, int x, int y, int w, int h, D3DCOLOR col) {
    DrawBox(dev, x, y, 18, 2, col); DrawBox(dev, x, y, 2, 18, col);
    DrawBox(dev, x + w - 18, y, 18, 2, col); DrawBox(dev, x + w - 2, y, 2, 18, col);
    DrawBox(dev, x, y + h - 2, 18, 2, col); DrawBox(dev, x, y + h - 18, 2, 18, col);
    DrawBox(dev, x + w - 18, y + h - 2, 18, 2, col); DrawBox(dev, x + w - 2, y + h - 18, 2, 18, col);
}

void RenderGothicOccultUI(LPDIRECT3DDEVICE9 dev) {
    if ((GetAsyncKeyState(cfgToggleKey) & 1) || (GetAsyncKeyState(VK_INSERT) & 1)) {
        bShowMenu = !bShowMenu;
    }
    if (!bShowMenu) return;

    if (GetAsyncKeyState(VK_UP) & 1)   selectedIdx = (selectedIdx - 1 + totalItems) % totalItems;
    if (GetAsyncKeyState(VK_DOWN) & 1) selectedIdx = (selectedIdx + 1) % totalItems;

    if (items[selectedIdx].isWeaponSelector) {
        if (GetAsyncKeyState(VK_LEFT) & 1)  selectedWeaponIdx = (selectedWeaponIdx - 1 + totalWeapons) % totalWeapons;
        if (GetAsyncKeyState(VK_RIGHT) & 1) selectedWeaponIdx = (selectedWeaponIdx + 1) % totalWeapons;
    }

    if (GetAsyncKeyState(VK_RETURN) & 1) {
        if (items[selectedIdx].isWeaponSelector) {
            TriggerSpawnWeapon(weaponList[selectedWeaponIdx].id);
        } else if (items[selectedIdx].active) {
            *items[selectedIdx].active = !(*items[selectedIdx].active);
        }
    }

    int x = cfgPosX, y = cfgPosY, w = cfgWidth, h = cfgHeight;
    int rowH = 38;
    int startY = y + 58;

    if (GetAsyncKeyState(VK_LBUTTON) & 1) {
        POINT pt;
        GetCursorPos(&pt);
        ScreenToClient(GetForegroundWindow(), &pt);

        for (int i = 0; i < totalItems; i++) {
            int ry = startY + (i * (rowH + 6));
            if (pt.x >= x + 16 && pt.x <= x + w - 16 && pt.y >= ry && pt.y <= ry + rowH) {
                selectedIdx = i;
                if (items[i].isWeaponSelector) {
                    if (pt.x >= x + 215 && pt.x <= x + 245) {
                        selectedWeaponIdx = (selectedWeaponIdx - 1 + totalWeapons) % totalWeapons;
                    } else if (pt.x >= x + w - 48 && pt.x <= x + w - 16) {
                        selectedWeaponIdx = (selectedWeaponIdx + 1) % totalWeapons;
                    } else {
                        TriggerSpawnWeapon(weaponList[selectedWeaponIdx].id);
                    }
                } else if (items[i].active) {
                    *items[i].active = !(*items[i].active);
                }
            }
        }
        if (pt.x >= x + w - 34 && pt.x <= x + w - 10 && pt.y >= y + 10 && pt.y <= y + 34) {
            bShowMenu = false;
        }
    }

    D3DCOLOR bgAbyssal   = D3DCOLOR_ARGB(244, 18, 2, 4);
    D3DCOLOR rowDormant  = D3DCOLOR_ARGB(195, 34, 5, 8);
    D3DCOLOR rowInvoked  = D3DCOLOR_ARGB(225, 92, 10, 14);
    D3DCOLOR bloodBright = D3DCOLOR_ARGB(255, 220, 20, 24);
    D3DCOLOR bloodDim    = D3DCOLOR_ARGB(255, 125, 12, 16);
    D3DCOLOR btnSelector = D3DCOLOR_ARGB(240, 65, 8, 12);

    DrawBox(dev, x, y, w, h, bgAbyssal);
    DrawBorder(dev, x + 3, y + 3, w - 6, h - 6, bloodDim);
    DrawGothicCorners(dev, x, y, w, h, bloodBright);

    DrawBox(dev, x + 14, y + 44, w - 28, 2, bloodBright);
    DrawBox(dev, x + 32,  y + 46, 3, 10, bloodBright);
    DrawBox(dev, x + 205, y + 46, 3, 12, bloodBright);
    DrawBox(dev, x + w - 42, y + 46, 3, 9, bloodBright);

    float rot = (float)(GetTickCount64() % 36000) * (3.14159265f / 18000.0f);
    DrawOccultPentagram(dev, x + (w * 0.5f), y + (h * 0.54f), 130.0f, rot, D3DCOLOR_ARGB(115, 185, 16, 20));

    for (int i = 0; i < totalItems; i++) {
        int ry = startY + (i * (rowH + 6));
        bool active = (!items[i].isWeaponSelector && items[i].active && *items[i].active);
        bool hover  = (selectedIdx == i);

        DrawBox(dev, x + 16, ry, w - 32, rowH, active ? rowInvoked : rowDormant);
        DrawBorder(dev, x + 16, ry, w - 32, rowH, hover ? bloodBright : bloodDim);

        if (hover) {
            DrawBloodDrop(dev, x + 23, ry + 12, bloodBright);
        }

        if (items[i].isWeaponSelector) {
            DrawBox(dev, x + 218, ry + 5, w - 238, rowH - 10, btnSelector);
            DrawBorder(dev, x + 218, ry + 5, w - 238, rowH - 10, bloodBright);
        }
    }

    DrawBox(dev, x + 14, y + h - 28, w - 28, 1, bloodDim);

    IDirect3DSurface9* bb = nullptr;
    if (SUCCEEDED(dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb))) {
        HDC hdc = nullptr;
        if (SUCCEEDED(bb->GetDC(&hdc))) {
            HFONT fTitle = CreateFontW(18, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Old English Text MT");
            HFONT fItem  = CreateFontW(13, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI Symbol");
            HFONT fSub   = CreateFontW(11, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Courier New");
            HFONT oldF   = (HFONT)SelectObject(hdc, fTitle);
            SetBkMode(hdc, TRANSPARENT);

            SetTextColor(hdc, RGB(240, 28, 32));
            const wchar_t* hdr = L"\u26E7  MH2Debuggothik_v0.01  \u26E7";
            TextOutW(hdc, x + 88, y + 13, hdr, (int)wcslen(hdr));

            SelectObject(hdc, fItem);
            SetTextColor(hdc, RGB(225, 38, 42));
            TextOutW(hdc, x + w - 26, y + 12, L"\u2715", 1);

            for (int i = 0; i < totalItems; i++) {
                int ry = startY + (i * (rowH + 6));
                bool hover = (selectedIdx == i);

                SetTextColor(hdc, hover ? RGB(255, 230, 230) : RGB(210, 155, 160));
                TextOutW(hdc, x + 40, ry + 11, items[i].name, (int)wcslen(items[i].name));

                if (items[i].isWeaponSelector) {
                    wchar_t wBuf[64];
                    swprintf_s(wBuf, L"< %s >", weaponList[selectedWeaponIdx].name);
                    SetTextColor(hdc, RGB(255, 70, 75));
                    TextOutW(hdc, x + 226, ry + 11, wBuf, (int)wcslen(wBuf));
                } else {
                    bool active = (items[i].active && *items[i].active);
                    bool found  = (*items[i].addrPtr != 0);
                    const wchar_t* st = !found ? L"[ N/A ]" : (active ? L"[ \u26E7 ON ]" : L"[ OFF ]");
                    SetTextColor(hdc, !found ? RGB(185, 135, 45) : (active ? RGB(255, 45, 50) : RGB(135, 70, 75)));
                    TextOutW(hdc, x + w - 92, ry + 11, st, (int)wcslen(st));
                }
            }

            SelectObject(hdc, fSub);
            SetTextColor(hdc, RGB(175, 90, 95));
            const wchar_t* ftr = L"\u2625 TAP / < > : SELECT WEAPON   F1 : SEAL \u2625";
            TextOutW(hdc, x + 46, y + h - 21, ftr, (int)wcslen(ftr));

            SelectObject(hdc, oldF);
            DeleteObject(fTitle);
            DeleteObject(fItem);
            DeleteObject(fSub);
            bb->ReleaseDC(hdc);
        }
        bb->Release();
    }
}

// ==========================================
// 4. HOOK DIRECTX 9 & MEMORY PATCH LOOP
// ==========================================
typedef HRESULT(APIENTRY* EndScene_t)(LPDIRECT3DDEVICE9);
EndScene_t oEndScene = nullptr;
BYTE origBytes[5] = { 0 };

HRESULT APIENTRY hkEndScene(LPDIRECT3DDEVICE9 dev) {
    DWORD old;
    VirtualProtect((void*)oEndScene, 5, PAGE_EXECUTE_READWRITE, &old);
    memcpy((void*)oEndScene, origBytes, 5);
    VirtualProtect((void*)oEndScene, 5, old, &old);

    RenderGothicOccultUI(dev);
    HRESULT res = oEndScene(dev);

    VirtualProtect((void*)oEndScene, 5, PAGE_EXECUTE_READWRITE, &old);
    *(BYTE*)oEndScene = 0xE9;
    *(DWORD*)((BYTE*)oEndScene + 1) = (DWORD)hkEndScene - (DWORD)oEndScene - 5;
    VirtualProtect((void*)oEndScene, 5, old, &old);
    return res;
}

void ApplyCheats() {
    PatchNop(addrGodMode,      origGodMode,      patchedGodMode,      6, bGodMode);
    PatchNop(addrInfAmmo,      origInfAmmo,      patchedInfAmmo,      3, bInfAmmo);
    PatchNop(addrInfStamina,   origInfStamina,   patchedInfStamina,   6, bInfStamina);
    PatchNop(addrNoFilter,     origNoFilter,     patchedNoFilter,     5, bNoFilter);
    PatchNop(addrAlwaysShadow, origAlwaysShadow, patchedAlwaysShadow, 6, bAlwaysShadow);
    PatchNop(addrDisableAI,    origDisableAI,    patchedDisableAI,    7, bDisableAI);

    if (addrFirstPerson && IsValidAddress(addrFirstPerson + 2)) {
        uintptr_t fpFlag = *(uintptr_t*)(addrFirstPerson + 2);
        if (IsValidAddress(fpFlag)) {
            SafeWriteByte(fpFlag, bFirstPerson ? 1 : 0);
        }
    }
}

DWORD WINAPI MainThread(LPVOID) {
    WriteLog("MH2Debuggothik_v0.01 (Prototype Build) Started.");
    Sleep(5000);
    ScanAllCheats();

    while (!GetModuleHandleA("d3d9.dll")) Sleep(100);
    IDirect3D9* pD3D = Direct3DCreate9(D3D_SDK_VERSION);
    if (!pD3D) {
        WriteLog("ERROR: Direct3DCreate9 gagal.");
        return 0;
    }

    D3DPRESENT_PARAMETERS pp = {};
    pp.Windowed = TRUE;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.hDeviceWindow = GetDesktopWindow();

    IDirect3DDevice
