# Azahar test controller
#
# Usage examples:
#   .\azahar.ps1 start -File .\netsurf\nsfb.3dsx -Fullscreen
#   .\azahar.ps1 capture -Out run.png
#   .\azahar.ps1 tap -Screen bottom -X 100 -Y 96
#   .\azahar.ps1 drag -Screen bottom -X 160 -Y 150 -X2 160 -Y2 60
#   .\azahar.ps1 key -Text "{DOWN}"
#   .\azahar.ps1 layout
#   .\azahar.ps1 status
#
# The script keeps the emulator topmost while it captures or sends input so
# another window cannot steal the frame between focus and capture.

param(
    [Parameter(Position = 0)]
    [ValidateSet('start','stop','restart','status','focus','capture',
                 'layout','tap','drag','key','type')]
    [string]$Action = 'status',

    [string]$File = '',
    [string]$Out = '',
    [ValidateSet('top','bottom')]
    [string]$Screen = 'bottom',
    [int]$X = 0,
    [int]$Y = 0,
    [int]$X2 = 0,
    [int]$Y2 = 0,
    [int]$Steps = 12,
    [int]$DelayMs = 18,
    [string]$Text = '',
    [ValidateSet('auto','print','screen')]
    [string]$Method = 'auto',
    [switch]$Fullscreen,
    [int]$Timeout = 30,
    [int]$Wait = 0
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$layoutPath = Join-Path $PSScriptRoot '.azahar_layout.json'
$azahar = 'C:\Program Files\Azahar\azahar.exe'

Add-Type @"
using System;
using System.Runtime.InteropServices;
public class AzCtl {
    [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref POINT p);
    [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int cx, int cy, uint flags);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int cmd);
    [DllImport("user32.dll")] public static extern bool IsIconic(IntPtr h);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, IntPtr pid);
    [DllImport("kernel32.dll")] public static extern uint GetCurrentThreadId();
    [DllImport("user32.dll")] public static extern bool AttachThreadInput(uint a, uint b, bool attach);
    [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
    [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
    [DllImport("user32.dll")] public static extern void mouse_event(uint flags, uint dx, uint dy, uint data, UIntPtr extra);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
    [DllImport("user32.dll")] public static extern IntPtr GetWindowDC(IntPtr h);
    [DllImport("user32.dll")] public static extern int ReleaseDC(IntPtr h, IntPtr dc);
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
    [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
}
"@
[void][AzCtl]::SetProcessDPIAware()

function Get-AzaharProcess {
    $p = Get-Process azahar -ErrorAction SilentlyContinue |
        Where-Object { $_.MainWindowHandle -ne 0 } |
        Sort-Object MainWindowTitle -Descending |
        Select-Object -First 1
    return $p
}

function Get-ClientInfo {
    param([IntPtr]$Hwnd)
    $r = New-Object AzCtl+RECT
    [void][AzCtl]::GetClientRect($Hwnd, [ref]$r)
    $p = New-Object AzCtl+POINT
    $p.X = 0; $p.Y = 0
    [void][AzCtl]::ClientToScreen($Hwnd, [ref]$p)
    return [pscustomobject]@{
        Width = $r.R - $r.L
        Height = $r.B - $r.T
        X = $p.X
        Y = $p.Y
    }
}

function Focus-Azahar {
    param([switch]$StayTopmost)
    $p = Get-AzaharProcess
    if (-not $p) { throw 'Azahar is not running.' }
    $h = $p.MainWindowHandle
    if ([AzCtl]::IsIconic($h)) { [void][AzCtl]::ShowWindow($h, 9) }
    $flags = 0x0001 -bor 0x0002 -bor 0x0040
    [void][AzCtl]::SetWindowPos($h, [IntPtr](-1), 0, 0, 0, 0, $flags)
    # Allow SetForegroundWindow from a background process.
    $cur = [AzCtl]::GetCurrentThreadId()
    $tid = [AzCtl]::GetWindowThreadProcessId($h, [IntPtr]::Zero)
    [void][AzCtl]::AttachThreadInput($cur, $tid, $true)
    [AzCtl]::keybd_event(0x12, 0, 0, [UIntPtr]::Zero)
    [AzCtl]::keybd_event(0x12, 0, 2, [UIntPtr]::Zero)
    [void][AzCtl]::SetForegroundWindow($h)
    [void][AzCtl]::AttachThreadInput($cur, $tid, $false)
    if (-not $StayTopmost) {
        [void][AzCtl]::SetWindowPos($h, [IntPtr](-2), 0, 0, 0, 0, $flags)
    }
    Start-Sleep -Milliseconds 250
    return $p
}

function Capture-Client {
    param([string]$Path, [string]$Mode = 'auto')
    $p = Focus-Azahar -StayTopmost
    $h = $p.MainWindowHandle
    $ci = Get-ClientInfo -Hwnd $h
    Add-Type -AssemblyName System.Drawing
    $bmp = New-Object System.Drawing.Bitmap $ci.Width, $ci.Height
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $ok = $false

    if ($Mode -eq 'print' -or $Mode -eq 'auto') {
        $hdc = $g.GetHdc()
        try {
            $ok = [AzCtl]::PrintWindow($h, $hdc, 2)
        } finally {
            $g.ReleaseHdc($hdc)
        }
        if ($ok) {
            # PrintWindow on an OpenGL surface can return an all-black image.
            $sample = $bmp.GetPixel($ci.Width / 2, $ci.Height / 2)
            if ($sample.R + $sample.G + $sample.B -lt 8 -and $Mode -eq 'auto') {
                $ok = $false
            }
        }
    }
    if (-not $ok) {
        $g.CopyFromScreen($ci.X, $ci.Y, 0, 0, $bmp.Size)
    }
    $g.Dispose()
    $dir = Split-Path -Parent $Path
    if ($dir -and -not (Test-Path $dir)) { New-Item -ItemType Directory -Path $dir | Out-Null }
    $bmp.Save($Path, [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
    [void][AzCtl]::SetWindowPos($h, [IntPtr](-2), 0, 0, 0, 0,
        0x0001 -bor 0x0002 -bor 0x0040)
    return [pscustomobject]@{ Path = $Path; Client = $ci; Printed = $ok }
}

function Get-Layout {
    param([switch]$Refresh)
    $p = Get-AzaharProcess
    if (-not $p) { throw 'Azahar is not running.' }
    $ci = Get-ClientInfo -Hwnd $p.MainWindowHandle
    if (-not $Refresh -and (Test-Path $layoutPath)) {
        $cached = Get-Content $layoutPath -Raw | ConvertFrom-Json
        if ($cached.clientWidth -eq $ci.Width -and
            $cached.clientHeight -eq $ci.Height) {
            return $cached
        }
    }
    $tmp = Join-Path $PSScriptRoot '.azahar_layout.png'
    [void](Capture-Client -Path $tmp -Mode 'screen')
    $py = 'python'
    $json = & $py (Join-Path $PSScriptRoot 'find_screens.py') $tmp $ci.Width $ci.Height
    if ($LASTEXITCODE -ne 0) { throw 'find_screens.py failed.' }
    $data = $json | ConvertFrom-Json
    $data | Add-Member -NotePropertyName clientWidth -NotePropertyValue $ci.Width
    $data | Add-Member -NotePropertyName clientHeight -NotePropertyValue $ci.Height
    $data | Add-Member -NotePropertyName clientX -NotePropertyValue $ci.X
    $data | Add-Member -NotePropertyName clientY -NotePropertyValue $ci.Y
    $data | ConvertTo-Json | Set-Content $layoutPath -Encoding ASCII
    return $data
}

function ConvertTo-DesktopPoint {
    param($Layout, [string]$Which, [int]$Lx, [int]$Ly)
    $ci = Get-ClientInfo -Hwnd (Get-AzaharProcess).MainWindowHandle
    $r = if ($Which -eq 'top') { $Layout.top } else { $Layout.bottom }
    $lw = if ($Which -eq 'top') { 400.0 } else { 320.0 }
    $lh = 240.0
    $x = $ci.X + $r[0] + ($Lx + 0.5) * (($r[2] - $r[0]) / $lw)
    $y = $ci.Y + $r[1] + ($Ly + 0.5) * (($r[3] - $r[1]) / $lh)
    return [pscustomobject]@{ X = [int][Math]::Round($x); Y = [int][Math]::Round($y) }
}

function Tap-Screen {
    param([string]$Which, [int]$Lx, [int]$Ly)
    $layout = Get-Layout
    $pt = ConvertTo-DesktopPoint -Layout $layout -Which $Which -Lx $Lx -Ly $Ly
    [void](Focus-Azahar)
    [void][AzCtl]::SetCursorPos($pt.X, $pt.Y)
    Start-Sleep -Milliseconds 60
    [AzCtl]::mouse_event(0x0002, 0, 0, 0, [UIntPtr]::Zero)
    Start-Sleep -Milliseconds 50
    [AzCtl]::mouse_event(0x0004, 0, 0, 0, [UIntPtr]::Zero)
    Start-Sleep -Milliseconds 120
    return $pt
}

function Drag-Screen {
    param([string]$Which, [int]$Lx, [int]$Ly, [int]$Lx2, [int]$Ly2,
          [int]$N, [int]$D)
    $layout = Get-Layout
    $a = ConvertTo-DesktopPoint -Layout $layout -Which $Which -Lx $Lx -Ly $Ly
    $b = ConvertTo-DesktopPoint -Layout $layout -Which $Which -Lx $Lx2 -Ly $Ly2
    [void](Focus-Azahar)
    [void][AzCtl]::SetCursorPos($a.X, $a.Y)
    Start-Sleep -Milliseconds 80
    [AzCtl]::mouse_event(0x0002, 0, 0, 0, [UIntPtr]::Zero)
    Start-Sleep -Milliseconds 80
    for ($i = 1; $i -le $N; $i++) {
        $x = [int]($a.X + ($b.X - $a.X) * $i / $N)
        $y = [int]($a.Y + ($b.Y - $a.Y) * $i / $N)
        [void][AzCtl]::SetCursorPos($x, $y)
        Start-Sleep -Milliseconds $D
    }
    [AzCtl]::mouse_event(0x0004, 0, 0, 0, [UIntPtr]::Zero)
    Start-Sleep -Milliseconds 120
    return @($a, $b)
}

function Start-Azahar {
    param([string]$Path, [switch]$Fs)
    $existing = Get-Process azahar -ErrorAction SilentlyContinue
    if ($existing) { $existing | Stop-Process -Force; Start-Sleep -Seconds 1 }
    if (-not (Test-Path $Path)) { throw "File not found: $Path" }
    $argLine = if ($Fs) { "-f `"$Path`"" } else { "`"$Path`"" }
    Start-Process -FilePath $azahar -ArgumentList $argLine | Out-Null
    $deadline = (Get-Date).AddSeconds($Timeout)
    $p = $null
    while ((Get-Date) -lt $deadline) {
        Start-Sleep -Milliseconds 400
        $p = Get-AzaharProcess
        if ($p) { break }
        if (-not (Get-Process azahar -ErrorAction SilentlyContinue)) {
            throw "Azahar exited while starting. Check the file path."
        }
    }
    if (-not $p) { throw "Azahar window did not appear within $Timeout s." }
    [void](Focus-Azahar -StayTopmost:$false)
    return $p
}

switch ($Action) {
    'start' {
        if (-not $File) {
            $File = Join-Path $root 'netsurf\nsfb.3dsx'
        }
        $p = Start-Azahar -Path $File -Fs:$Fullscreen
        if ($Wait -gt 0) { Start-Sleep -Seconds $Wait }
        Write-Output ("started pid={0} hwnd={1} title='{2}'" -f
            $p.Id, $p.MainWindowHandle, $p.MainWindowTitle)
    }
    'restart' {
        if (-not $File) { $File = Join-Path $root 'netsurf\nsfb.3dsx' }
        $p = Start-Azahar -Path $File -Fs:$Fullscreen
        Write-Output ("restarted pid={0} hwnd={1}" -f $p.Id, $p.MainWindowHandle)
    }
    'stop' {
        Get-Process azahar -ErrorAction SilentlyContinue | Stop-Process -Force
        Write-Output 'stopped'
    }
    'status' {
        $p = Get-AzaharProcess
        if (-not $p) { Write-Output 'not running'; break }
        $ci = Get-ClientInfo -Hwnd $p.MainWindowHandle
        Write-Output ("pid={0} hwnd={1} title='{2}' client={3}x{4} at {5},{6}" -f
            $p.Id, $p.MainWindowHandle, $p.MainWindowTitle,
            $ci.Width, $ci.Height, $ci.X, $ci.Y)
    }
    'focus' {
        $p = Focus-Azahar
        Write-Output ("focused pid={0}" -f $p.Id)
    }
    'capture' {
        if (-not $Out) { $Out = Join-Path $PSScriptRoot 'azahar_capture.png' }
        $r = Capture-Client -Path $Out -Mode $Method
        Write-Output ("captured {0} client={1}x{2} at {3},{4} printed={5}" -f
            $r.Path, $r.Client.Width, $r.Client.Height,
            $r.Client.X, $r.Client.Y, $r.Printed)
    }
    'layout' {
        $l = Get-Layout -Refresh
        Write-Output ("top={0} bottom={1} scale={2} fallback={3}" -f
            ($l.top -join ','), ($l.bottom -join ','), $l.scale, $l.fallback)
    }
    'tap' {
        $pt = Tap-Screen -Which $Screen -Lx $X -Ly $Y
        Write-Output ("tap {0} ({1},{2}) -> {3},{4}" -f
            $Screen, $X, $Y, $pt.X, $pt.Y)
    }
    'drag' {
        $pts = Drag-Screen -Which $Screen -Lx $X -Ly $Y -Lx2 $X2 -Ly2 $Y2 `
            -N $Steps -D $DelayMs
        Write-Output ("drag {0} ({1},{2}) -> ({3},{4})" -f
            $Screen, $X, $Y, $X2, $Y2)
    }
    'key' {
        [void](Focus-Azahar)
        Add-Type -AssemblyName System.Windows.Forms
        [System.Windows.Forms.SendKeys]::SendWait($Text)
        Write-Output ("key '{0}'" -f $Text)
    }
    'type' {
        [void](Focus-Azahar)
        Add-Type -AssemblyName System.Windows.Forms
        Set-Clipboard -Value $Text
        Start-Sleep -Milliseconds 100
        [System.Windows.Forms.SendKeys]::SendWait('^v')
        Write-Output 'typed'
    }
}
