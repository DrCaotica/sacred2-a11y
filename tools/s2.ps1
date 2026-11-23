# Test helper for Sacred 2 Remaster: focus the window, send keys (scan codes, so DirectInput sees them), screenshot.
# Usage: . tools\s2.ps1 ; S2-Key 'Down' ; S2-Shot 'C:\temp\a.png'
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
public static class S2Native {
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
    [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
    [StructLayout(LayoutKind.Sequential)] public struct KEYBDINPUT { public ushort wVk; public ushort wScan; public uint dwFlags; public uint time; public IntPtr dwExtraInfo; }
    [StructLayout(LayoutKind.Sequential)] public struct MOUSEINPUT { public int dx, dy; public uint mouseData, dwFlags, time; public IntPtr dwExtraInfo; }
    [StructLayout(LayoutKind.Explicit)] public struct INPUTUNION { [FieldOffset(0)] public KEYBDINPUT ki; [FieldOffset(0)] public MOUSEINPUT mi; }
    [StructLayout(LayoutKind.Sequential)] public struct INPUT { public uint type; public INPUTUNION u; }
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int cmd);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref POINT p);
    [DllImport("user32.dll")] public static extern uint SendInput(uint n, INPUT[] inputs, int size);
    [DllImport("user32.dll")] public static extern uint MapVirtualKey(uint code, uint type);
    [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
    [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    public static void Key(ushort vk, bool up, bool extended) {
        INPUT[] i = new INPUT[1];
        i[0].type = 1;
        i[0].u.ki.wVk = vk;
        i[0].u.ki.wScan = (ushort)MapVirtualKey(vk, 0);
        i[0].u.ki.dwFlags = 0x0008u | (up ? 0x0002u : 0u) | (extended ? 0x0001u : 0u);
        SendInput(1, i, Marshal.SizeOf(typeof(INPUT)));
    }
}
"@

$S2Dir = 'A:\SteamLibrary\steamapps\common\Sacred 2 Remaster'

function S2-Window { (Get-Process sacred2 -ErrorAction SilentlyContinue | Select-Object -First 1).MainWindowHandle }

function S2-Focus {
    $h = S2-Window
    if ($h) { [S2Native]::ShowWindow($h, 9) | Out-Null; [S2Native]::SetForegroundWindow($h) | Out-Null; Start-Sleep -Milliseconds 300 }
}

$S2Vk = @{ 'Up'=0x26; 'Down'=0x28; 'Left'=0x25; 'Right'=0x27; 'Enter'=0x0D; 'Esc'=0x1B; 'Space'=0x20; 'Tab'=0x09;
           'Home'=0x24; 'End'=0x23; 'PgUp'=0x21; 'PgDn'=0x22; 'Back'=0x08; 'Del'=0x2E; 'Ins'=0x2D;
           'Shift'=0x10; 'Ctrl'=0x11; 'Alt'=0x12; 'F1'=0x70; 'F2'=0x71; 'F3'=0x72; 'F4'=0x73; 'F5'=0x74; 'F6'=0x75;
           'F7'=0x76; 'F8'=0x77; 'F9'=0x78; 'F10'=0x79; 'F11'=0x7A; 'F12'=0x7B }
$S2Ext = @('Up','Down','Left','Right','Home','End','PgUp','PgDn','Del','Ins')

function S2-VkOf([string]$k) {
    if ($S2Vk.ContainsKey($k)) { return [uint16]$S2Vk[$k] }
    if ($k.Length -eq 1) { return [uint16][char]$k.ToUpper() }
    throw "unknown key $k"
}

# S2-Key 'Down'  or  S2-Key 'Ctrl+Shift+F12'
function S2-Key([string]$combo, [int]$holdMs = 60, [int]$afterMs = 400) {
    S2-Focus
    $parts = $combo -split '\+'
    foreach ($p in $parts) { [S2Native]::Key((S2-VkOf $p), $false, $S2Ext -contains $p); Start-Sleep -Milliseconds 20 }
    Start-Sleep -Milliseconds $holdMs
    [array]::Reverse($parts)
    foreach ($p in $parts) { [S2Native]::Key((S2-VkOf $p), $true, $S2Ext -contains $p); Start-Sleep -Milliseconds 20 }
    Start-Sleep -Milliseconds $afterMs
}

function S2-Type([string]$text) { foreach ($c in $text.ToCharArray()) { S2-Key ([string]$c) 30 80 } }

function S2-Shot([string]$path) {
    $h = S2-Window
    $r = New-Object S2Native+RECT
    [S2Native]::GetClientRect($h, [ref]$r) | Out-Null
    $p = New-Object S2Native+POINT
    [S2Native]::ClientToScreen($h, [ref]$p) | Out-Null
    $w = $r.Right - $r.Left; $hh = $r.Bottom - $r.Top
    $bmp = New-Object System.Drawing.Bitmap $w, $hh
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.CopyFromScreen($p.X, $p.Y, 0, 0, $bmp.Size)
    # Half size keeps the picture readable and small.
    $small = New-Object System.Drawing.Bitmap $bmp, ([int]($w / 2)), ([int]($hh / 2))
    $small.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose(); $bmp.Dispose(); $small.Dispose()
    $path
}

function S2-Log([int]$tail = 30) { Get-Content "$S2Dir\Sacred2A11y.log" -Tail $tail }

function S2-LatestDump { Get-ChildItem "$S2Dir\Sacred2A11y-dump-*.txt" | Sort-Object LastWriteTime | Select-Object -Last 1 }
