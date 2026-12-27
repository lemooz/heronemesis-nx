# Automated Ryujinx visual + log test harness for Marvel Nemesis NX.
# Runs MarvelNemesisNX.nro in Ryujinx 1.3.2, feeds scripted controller inputs,
# captures window screenshots, and collects logs/marvelnemesis_*.log.
param(
    [int]$Seconds = 35,
    [string]$RunName = "run1",
    [string]$ShotSeconds = "18,26,32",
    [string]$InputScript = ""
)
$ErrorActionPreference = "Stop"
$ryu = "D:\Downloads\ryujinx-1.3.2-win_x64\publish\Ryujinx.exe"
$nro = "D:\Projetos Dev\heronemesis-nx\switch\MarvelNemesisNX\MarvelNemesisNX.nro"
$sd  = "D:\Projetos Dev\heronemesis-nx\switch\MarvelNemesisNX"
$out = "D:\Projetos Dev\heronemesis-nx\build\emu_runs\$RunName"
New-Item -ItemType Directory -Force -Path $out | Out-Null

if (Get-Process -Name Ryujinx -ErrorAction SilentlyContinue) {
    Stop-Process -Name Ryujinx -Force -ErrorAction SilentlyContinue
    Start-Sleep -Seconds 1
}

$sdScript = Join-Path $sd "input_script.txt"
if ($InputScript) {
    Set-Content -Path $sdScript -Value $InputScript -Encoding ASCII
} elseif (Test-Path $sdScript) {
    Remove-Item $sdScript -Force
}

Add-Type -AssemblyName System.Drawing
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class RyuCap {
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  public delegate bool EnumProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc f, IntPtr l);
  public static IntPtr Biggest(uint want) {
    IntPtr best = IntPtr.Zero; long area = 0;
    EnumWindows((h, l) => {
      uint pid; GetWindowThreadProcessId(h, out pid); RECT r;
      if (pid == want && IsWindowVisible(h) && GetWindowRect(h, out r)) {
        long a = (long)(r.R - r.L) * (r.B - r.T); if (a > area) { area = a; best = h; }
      }
      return true;
    }, IntPtr.Zero);
    return best;
  }
}
"@

$shotAt = @($ShotSeconds -split ',' | Where-Object { $_ } | ForEach-Object { [int]$_ })
$p = Start-Process -FilePath $ryu -ArgumentList @("`"$nro`"") -PassThru `
     -RedirectStandardOutput (Join-Path $out "ryu_stdout.txt") `
     -RedirectStandardError  (Join-Path $out "ryu_stderr.txt")
Write-Output "Started Ryujinx PID=$($p.Id) for ${Seconds}s..."

$t0 = Get-Date
$taken = @{}
try {
    while (-not $p.HasExited) {
        $el = [int]((Get-Date) - $t0).TotalSeconds
        foreach ($s in $shotAt) {
            if ($el -ge $s -and -not $taken.ContainsKey($s)) {
                $taken[$s] = $true
                $h = [RyuCap]::Biggest([uint32]$p.Id)
                if ($h -ne [IntPtr]::Zero) {
                    $r = New-Object RyuCap+RECT
                    if ([RyuCap]::GetWindowRect($h, [ref]$r)) {
                        $w = $r.R - $r.L; $ht = $r.B - $r.T
                        if ($w -gt 100 -and $ht -gt 100) {
                            $bmp = New-Object System.Drawing.Bitmap($w, $ht)
                            $g = [System.Drawing.Graphics]::FromImage($bmp)
                            $hdc = $g.GetHdc()
                            [void][RyuCap]::PrintWindow($h, $hdc, 2)
                            $g.ReleaseHdc($hdc)
                            $g.Dispose()
                            $sp = Join-Path $out ("shot_{0:D3}s.png" -f $s)
                            $bmp.Save($sp, [System.Drawing.Imaging.ImageFormat]::Png)
                            $bmp.Dispose()
                            Write-Output "Saved screenshot: $sp (${w}x${ht})"
                        }
                    }
                }
            }
        }
        if ($el -ge $Seconds) { break }
        Start-Sleep -Milliseconds 500
    }
} finally {
    if (-not $p.HasExited) {
        Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
    }
    if (Test-Path $sdScript) { Remove-Item $sdScript -Force -ErrorAction SilentlyContinue }
}

$latestLog = Get-ChildItem (Join-Path $sd "logs") -Filter "marvelnemesis_*.log" | Sort-Object LastWriteTime -Descending | Select-Object -First 1
if ($latestLog) {
    Copy-Item $latestLog.FullName (Join-Path $out $latestLog.Name) -Force
    Write-Output "Latest log: $($latestLog.FullName) ($($latestLog.Length) bytes)"
}
Get-ChildItem $out -Name
