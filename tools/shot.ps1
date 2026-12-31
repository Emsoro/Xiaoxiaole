param(
    [string]$Out = "build\shot.png",
    [string]$Exe = '',
    [int]$Wait = 3,
    [switch]$Kill,
    [switch]$NoStart,
    [string]$AppArgs = '',
    [string]$Click = '',
    [string]$Drag = '',
    [string]$Release = '',
    [string]$Key = '',
    [string]$Move = '',
    [int]$Maximize = 0,
    [int]$AfterClickWait = 1,
    [switch]$HoldDrag
)
# Launches AnimalPop, optionally injects clicks / drags / keys, and captures the window to PNG.
# ASCII only so Windows PowerShell 5.1 reads it as ANSI.
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
public static class WinShot {
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
    [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref POINT p);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int cmd);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
    [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
    [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
    [DllImport("user32.dll")] public static extern void mouse_event(uint flags, uint dx, uint dy, uint data, UIntPtr extra);
    [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
    [DllImport("user32.dll")] public static extern uint MapVirtualKey(uint code, uint mapType);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr SendMessage(IntPtr h, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern bool PostMessage(IntPtr h, uint msg, IntPtr w, IntPtr l);
    static IntPtr LP(int x, int y) { return (IntPtr)((y << 16) | (x & 0xFFFF)); }
    // Input is delivered straight to the target window so it works even when the
    // desktop's foreground window belongs to another process.
    public static void Click(IntPtr h, int x, int y) {
        SendMessage(h, 0x0200, IntPtr.Zero, LP(x, y));
        System.Threading.Thread.Sleep(50);
        SendMessage(h, 0x0201, (IntPtr)1, LP(x, y));
        System.Threading.Thread.Sleep(60);
        SendMessage(h, 0x0202, IntPtr.Zero, LP(x, y));
    }
    public static void Drag(IntPtr h, int x1, int y1, int x2, int y2) {
        SendMessage(h, 0x0200, IntPtr.Zero, LP(x1, y1));
        System.Threading.Thread.Sleep(50);
        SendMessage(h, 0x0201, (IntPtr)1, LP(x1, y1));
        System.Threading.Thread.Sleep(50);
        for (int i = 1; i <= 8; i++) {
            int x = x1 + (x2 - x1) * i / 8; int y = y1 + (y2 - y1) * i / 8;
            SendMessage(h, 0x0200, (IntPtr)1, LP(x, y));
            System.Threading.Thread.Sleep(25);
        }
        SendMessage(h, 0x0202, IntPtr.Zero, LP(x2, y2));
    }
    // Press and drag without releasing, so a screenshot can capture mid-drag.
    public static void DragHold(IntPtr h, int x1, int y1, int x2, int y2) {
        SendMessage(h, 0x0200, IntPtr.Zero, LP(x1, y1));
        System.Threading.Thread.Sleep(50);
        SendMessage(h, 0x0201, (IntPtr)1, LP(x1, y1));
        System.Threading.Thread.Sleep(50);
        for (int i = 1; i <= 8; i++) {
            int x = x1 + (x2 - x1) * i / 8; int y = y1 + (y2 - y1) * i / 8;
            SendMessage(h, 0x0200, (IntPtr)1, LP(x, y));
            System.Threading.Thread.Sleep(25);
        }
    }
    public static void Release(IntPtr h, int x, int y) { SendMessage(h, 0x0202, IntPtr.Zero, LP(x, y)); }
    public static void MoveTo(IntPtr h, int x, int y) { SendMessage(h, 0x0200, IntPtr.Zero, LP(x, y)); }
    public static void Key(IntPtr h, byte vk) {
        SendMessage(h, 0x0100, (IntPtr)vk, (IntPtr)1);
        System.Threading.Thread.Sleep(50);
        SendMessage(h, 0x0101, (IntPtr)vk, (IntPtr)(1 | (1 << 30) | (1 << 31)));
    }
}
"@
[WinShot]::SetProcessDPIAware() | Out-Null

$root = Split-Path -Parent $PSScriptRoot
$exe = if ([string]::IsNullOrWhiteSpace($Exe)) { Join-Path $root "build\release\AnimalPop.exe" } else { Join-Path $root $Exe }
if (-not $NoStart) {
    if (-not [string]::IsNullOrWhiteSpace($AppArgs)) {
        Start-Process -FilePath $exe -ArgumentList $AppArgs -WorkingDirectory $root | Out-Null
    } else {
        Start-Process -FilePath $exe -WorkingDirectory $root | Out-Null
    }
}
$h = [IntPtr]::Zero
for ($i = 0; $i -lt 60; $i++) {
    Start-Sleep -Milliseconds 200
    $p = Get-Process AnimalPop -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($p) {
        $p.Refresh()
        if ($p.MainWindowHandle -ne [IntPtr]::Zero) { $h = $p.MainWindowHandle; break }
    }
}
if ($h -eq [IntPtr]::Zero) { Write-Output "window not found"; exit 1 }
[WinShot]::ShowWindow($h, 5) | Out-Null
if ($Maximize -eq 1) { [WinShot]::ShowWindow($h, 3) | Out-Null }
[WinShot]::SetForegroundWindow($h) | Out-Null
Start-Sleep -Milliseconds 500
if ($Maximize -eq 2) { [WinShot]::ShowWindow($h, 3) | Out-Null; [WinShot]::SetForegroundWindow($h) | Out-Null }

$wr = New-Object WinShot+RECT
[WinShot]::GetWindowRect($h, [ref]$wr) | Out-Null

function To-Screen([int]$cx, [int]$cy) {
    $pt = New-Object WinShot+POINT
    $pt.X = $cx; $pt.Y = $cy
    [WinShot]::ClientToScreen($h, [ref]$pt) | Out-Null
    return @($pt.X, $pt.Y)
}

Start-Sleep -Milliseconds ($Wait * 1000)

# Clicks / drags are given in 96-DPI logical client coordinates; convert to the
# window's physical client pixels using its DPI.
$winDpi = [WinShot]::GetDpiForWindow($h)
if ($winDpi -eq 0) { $winDpi = 96 }
$dipScale = [double]$winDpi / 96.0
function Px([string]$s) { return [int][Math]::Round(([double]$s) * $dipScale) }

if (-not [string]::IsNullOrWhiteSpace($Move)) {
    $parts = $Move.Split(',')
    [WinShot]::MoveTo($h, (Px $parts[0]), (Px $parts[1]))
    Start-Sleep -Milliseconds 400
}
if (-not [string]::IsNullOrWhiteSpace($Click)) {
    foreach ($c in $Click.Split(';')) {
        $parts = $c.Split(',')
        [WinShot]::Click($h, (Px $parts[0]), (Px $parts[1]))
        Start-Sleep -Milliseconds ($AfterClickWait * 1000)
    }
}
if (-not [string]::IsNullOrWhiteSpace($Drag)) {
    $parts = $Drag.Split(',')
    if ($HoldDrag) {
        [WinShot]::DragHold($h, (Px $parts[0]), (Px $parts[1]), (Px $parts[2]), (Px $parts[3]))
    } else {
        [WinShot]::Drag($h, (Px $parts[0]), (Px $parts[1]), (Px $parts[2]), (Px $parts[3]))
    }
    Start-Sleep -Milliseconds ($AfterClickWait * 1000)
}
if (-not [string]::IsNullOrWhiteSpace($Release)) {
    $parts = $Release.Split(',')
    [WinShot]::Release($h, (Px $parts[0]), (Px $parts[1]))
    Start-Sleep -Milliseconds ($AfterClickWait * 1000)
}
if (-not [string]::IsNullOrWhiteSpace($Key)) {
    foreach ($k in $Key.Split(';')) {
        $vk = 0
        switch ($k.Trim().ToLower()) {
            'esc' { $vk = 0x1B } 'escape' { $vk = 0x1B }
            'h' { $vk = 0x48 } 'r' { $vk = 0x52 } 'space' { $vk = 0x20 }
            'left' { $vk = 0x25 } 'up' { $vk = 0x26 } 'right' { $vk = 0x27 } 'down' { $vk = 0x28 }
            'enter' { $vk = 0x0D } 'tab' { $vk = 0x09 }
            default { $vk = 0 }
        }
        if ($vk -ne 0) { [WinShot]::Key($h, [byte]$vk); Start-Sleep -Milliseconds 300 }
    }
    Start-Sleep -Milliseconds 500
}

$r = New-Object WinShot+RECT
[WinShot]::GetWindowRect($h, [ref]$r) | Out-Null
$w = $r.R - $r.L
$hh = $r.B - $r.T
$outPath = if ([System.IO.Path]::IsPathRooted($Out)) { $Out } else { Join-Path $root $Out }
$bmp = New-Object System.Drawing.Bitmap $w, $hh
$g = [System.Drawing.Graphics]::FromImage($bmp)
$hdc = $g.GetHdc()
$ok = [WinShot]::PrintWindow($h, $hdc, 2)
$g.ReleaseHdc($hdc)
$g.Dispose()
if (-not $ok) {
    $g2 = [System.Drawing.Graphics]::FromImage($bmp)
    $g2.CopyFromScreen($r.L, $r.T, 0, 0, (New-Object System.Drawing.Size $w, $hh))
    $g2.Dispose()
}
$bmp.Save($outPath, [System.Drawing.Imaging.ImageFormat]::Png)
$bmp.Dispose()
Write-Output ("saved {0} size {1} by {2}" -f $outPath, $w, $hh)
if ($Kill) {
    Get-Process AnimalPop -ErrorAction SilentlyContinue | ForEach-Object { $_.CloseMainWindow() | Out-Null }
    Start-Sleep -Milliseconds 400
    Get-Process AnimalPop -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
}
