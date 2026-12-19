# Waits for something to go wrong in the running game, reports it and exits
# non-zero: an error dialog, a fault or failure in a log, a freeze (dumped to
# %LOCALAPPDATA%\CrashDumps for the stacks) or the game ending.
#
# usage: pwsh -File tools\watch_game\watch_game.ps1 -Game <game folder>
# (San Andreas or GTA V Enhanced; start it once the game has a window)
param([Parameter(Mandatory)][string]$Game)
Add-Type @'
using System; using System.Text; using System.Collections.Generic; using System.Runtime.InteropServices;
public static class Dialogs {
  delegate bool Proc(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] static extern bool EnumWindows(Proc p, IntPtr l);
  [DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr h, Proc p, IntPtr l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern IntPtr SendMessageTimeout(IntPtr h, int m, IntPtr w, StringBuilder s, int flags, int ms, out IntPtr result);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  static string Text(IntPtr h) { var s = new StringBuilder(2000); IntPtr r; SendMessageTimeout(h, 0x0D, (IntPtr)2000, s, 2, 500, out r); return s.ToString(); }
  // The words of every standard dialog box the process shows.
  public static List<string> Of(int wanted) {
    // Windows' own "Bad Image" and "Application Error" boxes belong to csrss,
    // so those are matched by title.
    var found = new List<string>();
    EnumWindows((h, l) => { uint pid; GetWindowThreadProcessId(h, out pid); var name = new StringBuilder(64); GetClassName(h, name, 64);
      bool isSystem = System.Text.RegularExpressions.Regex.IsMatch(Text(h), " - (Bad Image|Application Error|System Error|Entry Point Not Found|Ordinal Not Found)$");
      if ((pid == wanted || isSystem) && name.ToString() == "#32770") { var words = Text(h) + ":"; EnumChildWindows(h, (c, x) => { words += " " + Text(c); return true; }, IntPtr.Zero); found.Add(words); }
      return true; }, IntPtr.Zero);
    return found;
  }
}
'@
# Only the game in $Game: test copies run beside it.
$names = 'gta_sa', 'GTA5_Enhanced'
$process = Get-Process $names -ErrorAction Ignore |
  Where-Object { $_.Path -and (Split-Path $_.Path) -eq $Game.TrimEnd('\') } | Select-Object -First 1
if (-not $process) { throw "no game running from $Game" }
$name = $process.ProcessName
# San Andreas' plugins log under scripts\, GTA V's beside the game.
$scripts = Join-Path $Game 'scripts'
if (-not (Test-Path $scripts)) { $scripts = $Game }
$bad = 'fault:|failed|cannot |unreadable'
function Get-BadLines { Get-ChildItem $scripts -Filter 'multiverse_*.log' | Select-String -Pattern $bad | Where-Object { $_.Line -notmatch 'log: cannot open' } | ForEach-Object { "$($_.Filename): $($_.Line)" } }
$seen = @(Get-BadLines)
# Checks in a row (3 s apart) without an answer that count as a freeze.
$frozenAfter = 4
$silent = 0
while ($true) {
  Start-Sleep -Seconds 3
  $dialogs = [Dialogs]::Of($process.Id)
  $new = @(Get-BadLines | Where-Object { $_ -notin $seen })
  $process.Refresh()
  $silent = if ($process.HasExited -or $process.Responding) { 0 } else { $silent + 1 }
  if ($silent -eq $frozenAfter) {
    $dump = Join-Path $env:LOCALAPPDATA "CrashDumps\$name.hang.$($process.Id).dmp"
    New-Item -ItemType Directory -Force (Split-Path $dump) | Out-Null
    rundll32.exe "$env:SystemRoot\System32\comsvcs.dll,MiniDump" $process.Id $dump full | Out-Null
    "pid=$($process.Id) frozen, dump=$dump written=$(Test-Path $dump)"
    exit 1
  }
  if ($dialogs.Count -or $new.Count -or $process.HasExited) {
    "pid=$($process.Id) exited=$($process.HasExited)"
    $dialogs | ForEach-Object { "dialog: $_" }
    $new | Select-Object -First 20
    exit 1
  }
}
