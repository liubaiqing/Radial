import ctypes, time, sys
from ctypes import wintypes
from PIL import ImageGrab
u = ctypes.windll.user32
u.SetProcessDPIAware()
hwnd = u.FindWindowW(None, "迹线 Trace")
if not hwnd:
    print("窗口未找到"); sys.exit(2)
u.ShowWindow(hwnd, 9)
u.SetForegroundWindow(hwnd)
time.sleep(0.6)
rect = wintypes.RECT()
u.GetWindowRect(hwnd, ctypes.byref(rect))
cx, cy = (rect.left + rect.right) // 2, (rect.top + rect.bottom) // 2
u.SetCursorPos(cx, cy)
time.sleep(0.3)
VK_R = 0x52
u.keybd_event(VK_R, 0, 0, 0)
time.sleep(0.45)
img = ImageGrab.grab(bbox=(cx-200, cy-200, cx+200, cy+200))
u.keybd_event(VK_R, 0, 2, 0)
center = img.getpixel((200, 200))
hits = sum(1 for x in range(150, 250) for y in range(150, 250)
           if abs(img.getpixel((x, y))[0]-0x31) < 14 and abs(img.getpixel((x, y))[1]-0x27) < 14
           and abs(img.getpixel((x, y))[2]-0x44) < 14)
print("cursor_center_pixel", center, "ring_center_hits", hits)
img.save(r"build/shots/rkey-probe.png")
