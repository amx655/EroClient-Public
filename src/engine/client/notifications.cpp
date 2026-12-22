#include "notifications.h"

#include <base/detect.h>

#if defined(CONF_FAMILY_WINDOWS)
#include <engine/shared/config.h>
#include <windows.h>
#include <shellapi.h>

static NOTIFYICONDATAW s_Alert{};
static BOOL CALLBACK FindMinimized(HWND Window, LPARAM Param)
{
	DWORD Pid = 0;
	GetWindowThreadProcessId(Window, &Pid);
	if(Pid != GetCurrentProcessId() || !IsWindowVisible(Window) || !IsIconic(Window))
		return TRUE;
	*reinterpret_cast<HWND *>(Param) = Window;
	return FALSE;
}
static void RemoveAlert()
{
	if(s_Alert.hWnd)
		Shell_NotifyIconW(NIM_DELETE, &s_Alert);
	s_Alert = {};
}
#elif defined(CONF_PLATFORM_MACOS)
// Code is in src/macos/notification.mm.
void NotificationsNotifyMacOsInternal(const char *pTitle, const char *pMessage);
#elif defined(CONF_FAMILY_UNIX) && !defined(CONF_PLATFORM_ANDROID) && !defined(CONF_PLATFORM_HAIKU) && !defined(CONF_PLATFORM_EMSCRIPTEN) && !defined(CONF_PLATFORM_IOS)
#include <libnotify/notify.h>
#define NOTIFICATIONS_USE_LIBNOTIFY
#endif

void CNotifications::Init(const char *pAppname)
{
#if defined(NOTIFICATIONS_USE_LIBNOTIFY)
	notify_init(pAppname);
#endif
}

void CNotifications::Shutdown()
{
#if defined(CONF_FAMILY_WINDOWS)
	RemoveAlert();
#endif
#if defined(NOTIFICATIONS_USE_LIBNOTIFY)
	notify_uninit();
#endif
}

void CNotifications::Notify(const char *pTitle, const char *pMessage)
{
#if defined(CONF_FAMILY_WINDOWS)
	if(!g_Config.m_EroDesktopAlerts)
		return;
	HWND Window = nullptr;
	EnumWindows(FindMinimized, reinterpret_cast<LPARAM>(&Window));
	if(!Window)
		return;
	RemoveAlert();
	s_Alert.cbSize = sizeof(s_Alert);
	s_Alert.hWnd = Window;
	s_Alert.uID = 120;
	s_Alert.uFlags = NIF_ICON | NIF_INFO;
	s_Alert.hIcon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));
	s_Alert.dwInfoFlags = NIIF_INFO | NIIF_NOSOUND;
#ifdef NIIF_RESPECT_QUIET_TIME
	s_Alert.dwInfoFlags |= NIIF_RESPECT_QUIET_TIME;
#endif
	MultiByteToWideChar(CP_UTF8, 0, "EroClient", -1, s_Alert.szInfoTitle, 64);
	// Keep private chat text off the lock screen.
	const char *pBody = pMessage;
	MultiByteToWideChar(CP_UTF8, 0, pBody, -1, s_Alert.szInfo, 256);
	Shell_NotifyIconW(NIM_ADD, &s_Alert);
#elif defined(CONF_PLATFORM_MACOS)
	NotificationsNotifyMacOsInternal(pTitle, pMessage);
#elif defined(NOTIFICATIONS_USE_LIBNOTIFY)
	NotifyNotification *pNotif = notify_notification_new(pTitle, pMessage, "ddnet");
	if(pNotif)
	{
		notify_notification_show(pNotif, nullptr);
		g_object_unref(G_OBJECT(pNotif));
	}
#endif
}

INotifications *CreateNotifications()
{
	return new CNotifications();
}
