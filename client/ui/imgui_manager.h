#pragma once
#include "imgui_window_system.h"
#include "cursor_type.h"
#include <map>

struct ImGuiContext;

class CImGuiManager
{
public:
    static CImGuiManager &GetInstance();

    void Initialize();
    void VidInitialize();
    void Terminate();
    void NewFrame();
    bool KeyInput(bool keyDown, int keyNumber, const char *bindName);
    bool IsCursorRequired() { return m_WindowSystem.CursorRequired(); }
    static void TextInputCallback(const char *text);

private:
    CImGuiManager();
    ~CImGuiManager();
    CImGuiManager(const CImGuiManager &) = delete;
    CImGuiManager &operator=(const CImGuiManager &) = delete;

    void LoadFonts();
    void ApplyStyles();
    void UpdateMouseState();
    void UpdateCursorState();
    void UpdateTextInputState();
    void UpdateKeyModifiers();
    void HandleKeyInput(bool keyDown, int keyNumber);
    bool HandleMouseInput(bool keyDown, int keyNumber);
    void SetupConfig();
    void SetupKeyboardMapping();
    void SetupCursorMapping();
    void CheckVguiApiPresence();
    static const char *GetClipboardText(ImGuiContext *context);
    static void SetClipboardText(ImGuiContext *context, const char *text);

    bool m_bWasCursorRequired = false;
    std::map<int, int> m_KeysMapping;
    std::map<int, VGUI_DefaultCursor> m_CursorMapping;
    CImGuiWindowSystem m_WindowSystem;
};
extern CImGuiManager &g_ImGuiManager;
