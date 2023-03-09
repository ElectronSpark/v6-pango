

#define COBJMACROS

#define _WIN32_WINNT 0x0601
#include <sdkddkver.h>
#include <windows.h>

//#include "winsdk-dwrite.h"
#include <dwrite_3.h>

#define MAKEINTATOMW(atom) \
((LPCWSTR)(UINT_PTR)atom)

#include <glib.h>

ATOM notif_window_class;
HWND notif_window_handle;

GThread *notif_window_thread;
HANDLE   notif_window_thread_quit;

static LRESULT CALLBACK notif_window_proc (HWND hwnd,
                                           UINT uMsg,
                                           WPARAM wParam,
                                           LPARAM lParam);

PTP_WAIT thread_pool_wait_item;
GMutex   thread_pool_lock;
gboolean thread_pool_quit;

extern IMAGE_DOS_HEADER __ImageBase;

static HMODULE
this_module (void)
{
  return (HMODULE) &__ImageBase;
}

static gboolean
register_notif_window_class (void)
{
  WNDCLASSEXW wndclassex;

  g_assert (notif_window_class == 0);

  memset (&wndclassex, 0, sizeof (wndclassex));
  wndclassex.cbSize = sizeof (wndclassex);
  wndclassex.hInstance = this_module ();
  wndclassex.lpszClassName = L"PangoWin32NotifWindowClass";
  wndclassex.lpfnWndProc = notif_window_proc;
  wndclassex.style = CS_NOCLOSE;
  wndclassex.hbrBackground = (HBRUSH) GetStockObject (NULL_BRUSH);

  notif_window_class = RegisterClassExW (&wndclassex);
  if (notif_window_class == 0)
    {
      DWORD code = GetLastError ();
      g_warning ("%s failed with error code %u",
                 "RegisterClassEx", (unsigned int) code);
      return FALSE;
    }

  return TRUE;
}

static gboolean
create_notif_window (void)
{
  g_assert (notif_window_class != 0);
  g_assert (notif_window_handle == NULL);

  notif_window_handle = CreateWindowExW (WS_EX_TOOLWINDOW,
                                         MAKEINTATOMW (notif_window_class),
                                         L"Pango Notifications Window",
                                         WS_POPUP,
                                         0, 0, 10, 10,
                                         NULL, NULL,
                                         this_module (),
                                         NULL);
  if (notif_window_handle == NULL)
    {
      DWORD code = GetLastError ();
      g_warning ("%s failed with error code %u",
                 "CreateWindowEx", (unsigned int) code);
      return FALSE;
    }

  return TRUE;
}

static LRESULT CALLBACK
notif_window_proc (HWND hwnd,
                   UINT uMsg,
                   WPARAM wParam,
                   LPARAM lParam)
{
  switch (uMsg)
    {
    case WM_FONTCHANGE:
      
    break;
    case WM_WINDOWPOSCHANGING:
    {
      WINDOWPOS *window_pos = (WINDOWPOS*) lParam;

      /* HWNDs can be made visible from outside our process,
       * so avoid showing our notification window */
      if (window_pos->flags & SWP_SHOWWINDOW)
        {
          window_pos->flags &= ~SWP_SHOWWINDOW;
          return 0;
        }
    }
    break;
    case WM_STYLECHANGING:
      if (wParam & GWL_STYLE)
        {
          STYLESTRUCT *style_struct = (STYLESTRUCT*) lParam;

          /* Similarly to visibility, an HWND can be disabled
           * from outside this process, so avoid that */
          if (style_struct->styleNew & WS_DISABLED)
            {
              style_struct->styleNew &= ~WS_DISABLED;
              return 0;
            }
        }
    break;
    case WM_SHOWWINDOW:
      if (wParam != 0)
        return 0;
    break;
    case WM_CLOSE:
      return 0;
    break;
    case WM_NCDESTROY:
      notif_window_handle = NULL;
    break;
    default:
    break;
    }

  return DefWindowProcW (hwnd, uMsg, wParam, lParam);
}

static gboolean
run_message_loop (void)
{
  MSG msg;

  while (PeekMessageW (&msg, NULL, 0, 0, PM_REMOVE))
    {
      if (msg.message == WM_QUIT)
        return TRUE;

      TranslateMessage (&msg);
      DispatchMessage (&msg);
    }

  return FALSE;
}

static void
notif_window_thread_event_loop (void)
{
  gboolean done = FALSE;
  DWORD objects_count = 1;

  while (!done)
    {
      DWORD ret = 0;

      ret = MsgWaitForMultipleObjectsEx (objects_count,
                                         &notif_window_thread_quit,
                                         INFINITE, QS_ALLINPUT, MWMO_ALERTABLE);
      if (ret == WAIT_OBJECT_0 + objects_count)
        {
          /* Messages */

          done = run_message_loop ();
        }
      else if (objects_count > 0 &&
               ret >= WAIT_OBJECT_0 &&
               ret < (WAIT_OBJECT_0 + objects_count - 1))
        {
          /* Quit event signaled */

          /* Post the quit "message" and drain the message queue */
          objects_count = 0;
          PostQuitMessage (0);
        }
      else switch (ret)
        {
        case WAIT_IO_COMPLETION: /* APC */
          /* This is sort like a spurious wake-up.
           * Nothing to do, just continue looping */
        break;
        case WAIT_FAILED:
          g_error ("%s failed with error code %u\n",
                   "MsgWaitForMultipleObjectsEx",
                   (unsigned int) GetLastError ());
        break;
        default:
          g_error ("%s returned unexpected value %u",
                   "MsgWaitForMultipleObjectsEx",
                   (unsigned int) ret);
        break;
        }
    }
}

typedef struct {
  GCond  cond;
  GMutex mutex;
  int    success;
} ThreadSetup;

static gboolean
notif_window_in_thread_initialize (ThreadSetup *setup)
{
  /* TODO: Move lock() down? */
  g_mutex_lock (&setup->mutex);

  setup->success = register_notif_window_class () &&
                   create_notif_window ();

  g_cond_signal (&setup->cond);
  g_mutex_unlock (&setup->mutex);

  return setup->success;
}

static void
notif_window_in_thread_finalize (void)
{
  g_assert_null (notif_window_handle);

  if (!UnregisterClassW (MAKEINTATOMW (notif_window_class), this_module ()))
    {
      DWORD code = GetLastError ();
      g_warning ("%s failed with error code %u",
                 "UnregisterClass", (unsigned int) code);
    }
  else
    {
      notif_window_class = 0;
    }
}

static gpointer
notif_window_thread_main (gpointer user_data)
{
  if (!notif_window_in_thread_initialize ((ThreadSetup*) user_data))
    goto cleanup;

  run_message_loop ();

cleanup:
  notif_window_in_thread_finalize ();

  return NULL;
}

static gboolean
notif_window_initialize (void)
{
  ThreadSetup setup = {.success = -1};

  g_assert (notif_window_thread_quit == NULL);

  notif_window_thread_quit = CreateEventW (NULL, TRUE, FALSE, NULL);
  if (!notif_window_thread_quit)
    {
      DWORD code = GetLastError ();
      g_critical ("%s failed with error code %u",
                  "CreateEvent", (unsigned int) code);
      return FALSE;
    }

  g_mutex_init (&setup.mutex);
  g_cond_init (&setup.cond);

  notif_window_thread = g_thread_try_new ("PangoWin32 Notifications Thread",
                                          notif_window_thread_main,
                                          NULL,
                                          NULL);
  if (!notif_window_thread)
    {
      g_critical ("Could not create thread for PangoWin32FontMap change notifications");
      return FALSE;
    }

  g_mutex_lock (&setup.mutex);
  while (setup.success < 0)
    g_cond_wait (&setup.cond, &setup.mutex);

  g_mutex_unlock (&setup.mutex);
  g_cond_clear (&setup.cond);
  g_mutex_clear (&setup.mutex);

  return setup.success;
}

static void
notif_window_finalize (void)
{
  if (notif_window_thread)
    {
      g_assert_nonnull (notif_window_thread_quit);

      if (!SetEvent (notif_window_thread_quit))
        {
          DWORD code = GetLastError ();
          g_error ("%s failed with error code %u",
                   "SetEvent", (unsigned int) code);
        }

      g_thread_join (notif_window_thread);

      notif_window_thread = NULL;
    }

  if (notif_window_thread_quit)
    {
      CloseHandle (notif_window_thread_quit);
      notif_window_thread_quit = NULL;
    }
}

typedef struct {
  gboolean   recurring;
  void     (*callback) (void*);
  void      *user_data;
  HANDLE     handle;
} BackgroundWaitData;

static void
background_wait_completed (PTP_CALLBACK_INSTANCE  instance,
                           void                  *context,
                           PTP_WAIT               thread_pool_wait_item,
                           TP_WAIT_RESULT         result)
{
  BackgroundWaitData *data = (BackgroundWaitData*) context;

  if (result != WAIT_OBJECT_0)
    {
      g_critical_once ("Background wait notified with result %u"
                       " (expected WAIT_OBJECT_0)",
                       (unsigned int) result);
      return;
    }

  g_assert_nonnull (data);
  g_assert_nonnull (data->callback);

  data->callback (data->user_data);

  if (data->recurring)
    {
      g_mutex_lock (&thread_pool_lock);

      if (!thread_pool_quit)
        SetThreadpoolWait (thread_pool_wait_item, data->handle, NULL);

      g_mutex_unlock (&thread_pool_lock);
    }
}

static void CALLBACK
BackgroundWaitCompleted (PTP_CALLBACK_INSTANCE  instance,
                         void                  *context,
                         PTP_WAIT               thread_pool_wait_item,
                         TP_WAIT_RESULT         result)
{
  gboolean caught_exception = FALSE;

  /* As written in the book "Concurrent Programming on Windows" (J.Duffy),
   * the Vista Thread Pool sets up a SEH for stack overflow exceptions.
   * The handler traps exceptions and continunes execution of the program
   * as if nothing happended, which can lead to hard-to-diagnose bugs.
   * Here we set our own handler to avoid this */

  __try
    {
      background_wait_completed (instance, context, thread_pool_wait_item, result);
    }
  __except (GetExceptionCode () == EXCEPTION_STACK_OVERFLOW ?
            EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
      caught_exception = TRUE;
    }

  if (caught_exception)
    g_error ();
}

static gboolean
background_wait_add (HANDLE   handle,
                     void   (*callback) (void*),
                     void    *user_data)
{
  BackgroundWaitData *data;
  PTP_WAIT thread_pool_wait_item;

  /* TODO:
   * - use the global wait item
   * - initialize the lock */

  g_assert_nonnull (handle);
  g_assert_nonnull (callback);

  data = g_new0 (BackgroundWaitData, 1);
  data->callback = callback;
  data->user_data = user_data;
  data->handle = handle;
  data->recurring = TRUE;

  thread_pool_wait_item = CreateThreadpoolWait (background_wait_completed,
                                                data,
                                                NULL);
  if (!thread_pool_wait_item)
    {
      DWORD code = GetLastError ();
      g_critical ("%s failed with error code %u",
                  "CreateThreadpoolWait", (unsigned int) code);
      g_free (data);
      return FALSE;
    }

  SetThreadpoolWait (thread_pool_wait_item, handle, NULL);
}

static void
background_wait_remove ()
{
  g_mutex_lock (&thread_pool_lock);

  thread_pool_quit = TRUE;
  SetThreadpoolWait (thread_pool_wait_item, NULL, NULL);

  g_mutex_unlock (&thread_pool_lock);

  WaitForThreadpoolWaitCallbacks (thread_pool_wait_item, TRUE);
  CloseThreadpoolWait (thread_pool_wait_item);
}

static gboolean
dwrite_notifications_initialize (IDWriteFontCollection *font_collection)
{
  IDWriteFontCollection3 *font_collection3 = NULL;
  gboolean done = FALSE;
  HRESULT hr = S_OK;

  /* Since Win10 Build 20348 */
  hr = IDWriteFontCollection_QueryInterface (font_collection,
                                             IID_IDWriteFontCollection3,
                                             &font_collection3);
  if (font_collection3)
    {
      HANDLE handle = IDWriteFontCollection3_GetExpirationEvent (font_collection3);

      if (handle != NULL && background_wait_add (handle))
        done = TRUE;

      IDWriteFontCollection_Release (font_collection3);
    }

  return done;
}

static void
dwrite_notifications_finalize (void)
{
  /* TODO */
  background_wait_remove ();

  /* The HANDLE returned by ::GetExpirationEvent()
   * most not be freed */
}

gboolean
font_notifications_start (IDWriteFontCollection *font_collection)
{
  /* Path 1: use the event HANDLE returned by
   * IDWriteFontCollection3::GetExpirationEvent() */

  if (dwrite_notifications_initialize ())
    return TRUE;

  /* Path 2: set up a hidden notification window
   * and listen for WM_FONTCHANGE broadcasts */

  if (notif_window_initialize ())
    return TRUE;

  return FALSE;
}

void
font_notifications_stop (void)
{
  dwrite_notifications_finalize ();
  notif_window_finalize ();
}
