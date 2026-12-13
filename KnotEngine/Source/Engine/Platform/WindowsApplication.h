#pragma once

#include "EngineAPI.h"

#include "Core/CoreTypes.h"
#include "Core/Input/InputSnapshot.h"
#include "Platform/WindowsInput.h"
#include "Platform/WindowsWindow.h"

#include <Windows.h>
#include <optional>

// Windows 애플리케이션과 메시지 루프를 관리하는 객체
// Windows Class 등록, 여러 FWindowsWindow 관리, WndProc에서 HWND → FWindowsWindow 맵핑
class ENGINE_API FWindowsApplication
{
public:
	FWindowsApplication() = default;
	~FWindowsApplication() = default;

	void Startup(HINSTANCE InInstance, int ShowCmd);
	void Show();
	
	using FMessageHandler = LRESULT (*)(HWND, UINT, WPARAM, LPARAM);

	void SetMessageHandler(FMessageHandler Handler) { MessageHandler = Handler; }
	void PumpMessages();
	void Shutdown();

	std::optional<FWindowSize> ConsumePendingResize();

	FWindowsWindow& GetWindow() { return Window; }
	const FWindowsWindow& GetWindow() const { return Window; }
	const FInputSnapshot& GetInputSnapshot() const { return InputSnapshot; }

	bool WarpCursor(const FVector2& Position) { return WindowsInput.WarpCursor(Position); }
	void SetCursorVisible(bool bVisible) { WindowsInput.SetCursorVisible(bVisible); }

	void RequestExit() { bIsExitRequested = true; }
	bool IsExitRequested() const { return bIsExitRequested; }
	bool IsResizing() const { return bIsResizing; }

private:
	static LRESULT CALLBACK WindowProc(HWND WindowHandle, UINT Message, WPARAM WParam, LPARAM LParam);
	LRESULT ProcessMessage(HWND WindowHandle, UINT Message, WPARAM WParam, LPARAM LParam);

	FMessageHandler MessageHandler = nullptr;
	HINSTANCE Instance = nullptr;
	FWindowsWindow Window;
	FWindowsInput WindowsInput;
	FInputSnapshot InputSnapshot;

	bool bIsExitRequested = false;
	bool bIsResizing = false;
	std::optional<FWindowSize> PendingResize;
};
