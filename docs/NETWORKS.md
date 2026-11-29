# Finding people on several subnets / VLANs

Inside one subnet MANARA needs no setup: it announces itself by multicast and broadcast, and also sends direct
announcements to every address of its own subnet (/22 to /30).

Broadcast and multicast do not cross a router. For people in other subnets list those subnets, one per line, in a
file called `networks.txt` (lines starting with `#` are comments):

```
# Accounting
192.168.20.0/24
# Warehouse
10.0.5.0/24
```

Put the file either next to `lmc.exe` or in the per-user folder shown in *Help -> Save Diagnostics Report*
(no administrator rights needed there). Restart MANARA. Every device that lists the other's subnet will find it.
List the same subnets on every device (or in the installer folder you distribute).

Limits: ranges from /16 to /30; at most 2048 addresses in total. The router/firewall (e.g. MikroTik) must allow
UDP and TCP between the subnets on the MANARA ports; otherwise nothing can be found whatever the program does.
Not yet tested on a real multi-subnet network.
