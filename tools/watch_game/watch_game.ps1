# Waits for something to go wrong in the running game, reports it and exits
# non-zero: an error dialog, a fault or failure in a log, or the game ending.
#
# usage: pwsh -File tools\watch_game\watch_game.ps1 -Game <San Andreas folder>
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
$process = Get-Process gta_sa -ErrorAction Stop |
  Where-Object { $_.Path -eq (Join-Path $Game 'gta_sa.exe') } | Select-Object -First 1
if (-not $process) { throw "no game running from $Game" }
$scripts = Join-Path $Game 'scripts'
$bad = 'fault:|failed|cannot |unreadable'
function Get-BadLines { Get-ChildItem $scripts -Filter 'multiverse_*.log' | Select-String -Pattern $bad | ForEach-Object { "$($_.Filename): $($_.Line)" } }
$seen = @(Get-BadLines)
while ($true) {
  Start-Sleep -Seconds 3
  $dialogs = [Dialogs]::Of($process.Id)
  $new = @(Get-BadLines | Where-Object { $_ -notin $seen })
  $process.Refresh()
  if ($dialogs.Count -or $new.Count -or $process.HasExited) {
    "pid=$($process.Id) exited=$($process.HasExited)"
    $dialogs | ForEach-Object { "dialog: $_" }
    $new | Select-Object -First 20
    exit 1
  }
}
