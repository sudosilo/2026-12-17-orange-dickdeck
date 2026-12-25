// Termbeat's skins and everything they type. Nothing here runs, it is only words on a screen.
// ORANGE PHONE EDIT
#pragma once
#include "tb_types.h"

enum { SK_PAPER, SK_HACKER, SK_DOS, SK_LISA, SK_WIN, SK_KALI, SK_DROID, SK_PS, SK_LINUX, NSKIN };
// new decks take the first skin in this order that no other deck is showing
static const Skin SKINS[NSKIN] = {
  { "PAPER", "$ ", 0xEDEEE9, 0xF7F7F3, 0x1E2320, 0x6A6F68, 0x2B5D4E, 0xD97F3C },
  { "HACKER", "root@ghost:~# ", 0x050805, 0x0B120B, 0x39FF88, 0x2C9C5B, 0x39FF14, 0xB6FF4D },
  { "MS-DOS", "C:\\>", 0x000000, 0x202020, 0xD0D0D0, 0x989898, 0xD0D0D0, 0xFFFF55 },
  { "MAC / LISA", "> ", 0xFFFFFF, 0xE4E4E4, 0x000000, 0x666666, 0x000000, 0xF78200 },
  { "WINDOWS", "C:\\Users\\dev>", 0x00007A, 0x0000A6, 0xF2F2F2, 0xB9B9E0, 0xF2F2F2, 0xFFD35C },
  { "KALI", "kali@kali:~$ ", 0x08090C, 0x182634, 0x3FC6FF, 0x2C8FBF, 0x0FA9E6, 0xFF3864 },
  { "ANDROID", "dev:/sdcard $ ", 0x050505, 0x232323, 0xF2F2F2, 0x9A9A9A, 0x8BD1FF, 0xFFC24D },
  { "POWERSHELL", "PS C:\\> ", 0x012456, 0x0A3D7A, 0xEEEEEE, 0x9FB2D0, 0x5DC9F1, 0xF5D76E },
  { "LINUX", "dev@devbox:~$ ", 0x0B0B0B, 0x262626, 0xE4E4E4, 0x9A9A9A, 0x6FCF97, 0xF2C94C }
};

#define S_PAPER (1 << SK_PAPER)
#define S_HACK (1 << SK_HACKER)
#define S_DOS (1 << SK_DOS)
#define S_LISA (1 << SK_LISA)
#define S_WIN (1 << SK_WIN)
#define S_KALI (1 << SK_KALI)
#define S_DROID (1 << SK_DROID)
#define S_PS (1 << SK_PS)
#define S_LINUX (1 << SK_LINUX)
#define S_UNIX (S_PAPER | S_HACK | S_KALI | S_DROID | S_LINUX)
#define S_NEW (S_UNIX | S_WIN | S_PS)

static const Say SAYS[] = {
  { S_NEW, "npm install", "added @@@ packages in @.@s" },
  { S_NEW, "npm run build", "modules transformed: @@\nbuild complete, dist/ ready" },
  { S_NEW, "npm audit fix", "0 vulnerabilities found" },
  { S_NEW, "git status", "On branch main\nnothing to commit" },
  { S_NEW, "git commit -m \"fix it\"", "[main @@a@f@@] fix it\n 3 files changed" },
  { S_NEW, "git push origin main", "Writing objects: 100%, done." },
  { S_NEW, "git pull --rebase", "Fast-forward" },
  { S_UNIX, "ls -la src", "drwxr-xr-x  components\n-rw-r--r--  index.js" },
  { S_UNIX, "df -h", "/dev/sda1  @@%  /" },
  { S_UNIX, "ps aux | grep node", "node  @@@@  0.4  server.js" },
  { S_UNIX, "python3 -m http.server", "Serving HTTP on port 8000" },
  { S_UNIX, "pytest -q", "@@ passed in @.@@s" },
  { S_UNIX, "tar czvf backup.tar.gz .", "./index.html\n./app.js" },
  { S_UNIX, "grep -rn TODO .", "app.js:@@: // TODO later" },
  { S_UNIX, "sudo make me a sandwich", "Okay." },
  { S_UNIX, "make me a sandwich", "What? Make it yourself." },
  { S_UNIX, "man woman", "No manual entry for woman" },
  { S_UNIX, ":(){ :|:& };:", "bash: fork: retry\n(display only)" },
  { S_UNIX, "fortune | cowsay", " _________\n< ship it >\n ---------\n   \\  ^__^\n    \\ (oo)\\_____\n      (__)\\     )\\\n          ||---w|\n          ||   ||" },
  { S_UNIX, "sl", "      ====\n  __  |  |__D__\n |  |_|  _ ___ |\n |_____|_|_|_|_|\n  (_)   (_) (_)\n(you meant ls)" },
  { S_UNIX, "rev <<< stressed", "desserts" },
  { S_UNIX, "ping -c1 127.0.0.1", "64 bytes: time=0.0@@ ms\nno place like it" },
  { S_UNIX, "fortune bofh-excuses", "the server is on a smoke\nbreak" },
  { S_UNIX, "eject; eject -t", "(tray opens)\n(tray closes)" },
  { S_HACK | S_KALI, "nmap -sV 192.0.2.@@", "22/tcp open  ssh\n80/tcp open  http" },
  { S_HACK, "tcpdump -i wlan0 -c 20", "20 packets captured" },
  { S_HACK, "dig +short example.dev", "192.0.2.@@" },
  { S_HACK, "hack --the-planet", "HACK THE PLANET" },
  { S_HACK | S_KALI, "./takeover.sh 192.0.2.@", "[*] scanning\n[*] enhancing ... ok\n[+] ACCESS GRANTED\nyour computer is now\nmy other computer\n(movie scene)" },
  { S_HACK | S_KALI, "whoami", "root" },
  { S_KALI, "nikto -h target.local", "@ items reported" },
  { S_KALI, "whatweb target.local", "HTTP 200, HTML5" },
  { S_KALI, "john hashes.txt", "0 passwords cracked,\n1 left" },
  { S_KALI, "figlet PWNED", "###  # # # #  ### ##\n# #  # # # ## #   # #\n###  ### # ## ##  # #\n#    # # # #  ### ##" },
  { S_DROID, "adb devices", "List of devices attached\n@@a@f@  device" },
  { S_DROID, "termux-toast \"beat\"", "beat" },
  { S_DROID, "termux-vibrate -d 300", "bzzzt" },
  { S_DROID, "pkg upgrade -y", "@ packages upgraded" },
  { S_DROID, "getprop ro.product.model", "worlds smallest deck" },
  { S_DROID, "pkg install cmatrix", "Setting up cmatrix ..." },
  { S_LINUX, "sudo apt update", "@@ packages can be upgraded" },
  { S_LINUX, "systemctl status nginx", "active (running)" },
  { S_LINUX, "journalctl -xe", "Started Daily Cleanup." },
  { S_LINUX, "uname -a", "Linux devbox x86_64" },
  { S_LINUX, "sudo !!", "Sorry, try again.\nThis incident will be\nreported." },
  { S_WIN, "dir", "@@ File(s)  @@,@@@ bytes\n 5 Dir(s)" },
  { S_WIN, "ipconfig", "IPv4 Address: 192.0.2.@@" },
  { S_WIN, "tasklist | findstr node", "node.exe  @@@@  Console" },
  { S_WIN, "sfc /scannow", "Verification @@% complete." },
  { S_WIN, "shutdown /s /t 60", "Windows will shut down in\n1 minute. (it will not)" },
  { S_WIN, "shutdown /a", "The shutdown is cancelled." },
  { S_WIN, "net send * \"lunch?\"", "The message was sent.\n(this is not 2001)" },
  { S_WIN, "del jdbgmgr.exe", "(the teddy bear was never\na virus)" },
  { S_WIN, "color 0a", "(every hacker movie)" },
  { S_PS, "Get-ChildItem", "d----  dist\n-a---  app.js" },
  { S_PS, "Get-Process node", "@@@  @@  node" },
  { S_PS, "Get-Service W32Time", "Running  W32Time" },
  { S_PS, "Get-Help Get-Coffee", "Get-Coffee was not found.\nBrew it yourself." },
  { S_PS, "Invoke-Sandwich", "Invoke-Sandwich : not\nrecognized. Try sudo." },
  { S_PS, "(Get-Command).Count", "1@@@" },
  { S_DOS, "dir", " Volume in drive C is DOS\nGAMES     <DIR>\nCOMMAND  COM  54,645\n   @ file(s)" },
  { S_DOS, "ver", "MS-DOS Version 6.22" },
  { S_DOS, "mem", "655,360 bytes total\nconventional memory" },
  { S_DOS, "chkdsk", "0 bytes in bad sectors" },
  { S_DOS, "type autoexec.bat", "@ECHO OFF\nPROMPT $P$G\nLH MOUSE.COM\nSET BLASTER=A220 I5 D1" },
  { S_DOS, "debug", "-a 100\n0B3E:0100 mov ah,09\n0B3E:0102 int 21\n-q" },
  { S_DOS, "format c:", "WARNING, ALL DATA ON DRIVE\nC: WILL BE LOST!\nProceed (Y/N)?N" },
  { S_DOS, "type readme.txt", "(ANSI bomb blocked, Enter\nstill means Enter)" },
  { S_DOS, "ATDT 555-01@@", "CONNECT 2400\nWelcome, caller #@@@@" },
  { S_DOS, "oregon", "You have died of dysentery." },
  { S_DOS, "win", "Starting Windows 3.1 ..." },
  { S_DOS, "defrag c:", "####....... @@% complete" },
  { S_LISA, "HC", "The heap is ok" },
  { S_LISA, "TD", "D0=0000@@@@ A0=00@@@@@@\nPC=00@@@@@@ SR=2000" },
  { S_LISA, "P LisaDraw.text", "Pascal Compiler\n@@@@ lines, 0 errors" },
  { S_LISA, "L LisaDraw.obj", "Linker: @@ segments, @@@K" },
  { S_LISA, "R MacPaint", "(written here first)" },
  { S_LISA, "G 40E118", "Stolen from Apple Computer" },
  { S_LISA, "DM 4082E853", "WHAT ARE YOU STARING AT?" },
  { S_LISA, "moof", "Moof!" },
  { S_LISA, "G 0", " .------.\n | x  x |\n |  __  |\n '------'\n0000000F 00000003" },
  { S_LISA, "SET BOZO", "bozo bit set" },
  { S_LISA, "RS", "*bong*" }
};
#define NSAY (int)(sizeof(SAYS) / sizeof(SAYS[0]))
