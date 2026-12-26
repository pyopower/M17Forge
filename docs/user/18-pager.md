<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (c) 2026 M17Forge contributors -->

# Pager

On radios with `CONFIG_POCSAG` ([radios](23-radios.md)), **Tools > Pager** makes the radio a pager of DAPNET, the
amateur paging network ([hampager.de](https://hampager.de)). It needs a DAPNET transmitter in range: one of the
network's, or an MMDVM hotspot with DAPNET on. It only receives.

## Set it up

1. Open **Tools > Pager** and press **#**.
2. Press **2** and type your **RIC**, the number of your pager in DAPNET. Press **OK**.
3. Press **Back**. The pager is on.

| Setting | Values | Default | What it does |
|---|---|---|---|
| Frequency | Any the radio receives | 439.9875 | DAPNET's frequency. Type another if your transmitter uses it: 4399875 is 439.9875 MHz. A long **OK** brings the default back |
| RIC, RIC 2, RIC 3 | 1 to 2097151 | none | The pager numbers that are yours. A long **OK** clears one |
| Show all pages | On, Off | Off | Shows everyone's pages too. Only yours sound the tone |
| News | On, Off | On | Shows the news of the network's rubrics |
| Time zone | Network's, UTC-12 to UTC+14 | Network's | The network sends its local time, Central European time. Elsewhere pick your own: the pager then uses the network's UTC. It doesn't follow summer time by itself |

## Use it

| Key | Action |
|---|---|
| Up / Down, knob | turn the pages: yours, the newest first, then the news |
| **OK** | the messages |
| **#** | the settings |
| Back | leave: the channel or VFO comes back |

A page for you sounds the message tone, shows a banner and stays in **Messages** when you leave. The pager itself keeps the last
6 pages and 6 news while it is open.

The network sends the time about every 20 minutes and its news about every hour, so the clock and the news take a while
to appear. "UTC" beside the clock means that only UTC
was heard. "Network heard" counts the pages on the frequency: if it grows, reception works though nothing was for you.

While the pager is open the radio doesn't hear the channel. **PTT** still talks on it: the pager comes back once the
channel has been quiet for five seconds, with its list empty. Your pages are still in **Messages**.
