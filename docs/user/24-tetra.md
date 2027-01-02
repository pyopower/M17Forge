<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (c) 2026 M17Forge contributors -->

# TETRA receive

On radios with `CONFIG_TETRA` ([radios](23-radios.md)) the radio listens to TETRA calls: networks (TMO) and radios that
talk without one (direct mode, DMO). It only receives. Encrypted calls are shown and never played, unless you have the
network's key ([below](#encrypted-networks)).

Listening to networks that aren't yours may be restricted where you live.

## The voice

The speech tables belong to ETSI and no image carries them. Before it installs, the web installer has a
step for them: it links to ETSI's free archive and puts the tables into your image on your own computer (choose the .zip
as it is, without unpacking it); it remembers them for the next update. You can go on without the voice. Without them the calls show but make no sound, and the radio says so. A filled image is for your own radio: don't pass it on.

On the command line: `tools/tetra_tables.py ETSI.zip --image IMAGE.bin -o FILLED.bin`, then install the filled image.

## Open it

- **Tools > TETRA**, or
- in the VFO, the quick settings' **Mode** after the last mode: it says **TETRA**, and Back accepts it. It starts on the
  last cell heard, or on the VFO's frequency where **Search > From the VFO** says so. Back again is the VFO, in FM.

The screen shows the network (country and network code), the carrier, how well it is received, the group talking and who,
or why a call isn't heard. Digits type a frequency. The context key shows the cell. PTT does nothing there.

**The cells.** On a tall display the cell and its neighbors are below the call, each with its frequency, a
bar and its level in dBm, and how long ago the neighbors were measured:

| Sign | Meaning |
|---|---|
| **C** | A control carrier. Every neighbor a network names is one |
| **T** | A traffic carrier: the one a call is heard on, when it isn't the control one |
| Green | What the radio listens to |
| Orange | A neighbor stronger than this cell |

The neighbors are measured one at a time, each about every 10 to 30 s, while the screen is lit, the cell comes in well and
nobody talks; each takes about 0.1 s of the reception. In a call, and 10 s after it, they stay at their last level (**Neighbors held**) and only
the carrier heard moves. One clearly better twice in a row is moved to. Direct mode has no cells:
the line at the top names the repeater or gateway of a call.

Switched off with TETRA open, the radio starts in TETRA again, on the last cell. Back leads to the channel or VFO.

**Back**, and a long Back from any TETRA page, asks **Leave TETRA?** first: **OK** leaves, **Back** or 8 seconds stay. The
receiver goes on meanwhile. On a TETRA channel it doesn't ask: the channel goes on receiving.

The green LED lights while a call plays, and the backlight comes on; **Light on calls** in the options,
**Off**, leaves it as it is.

**Cell during a call.** The radio looks for a better cell by itself when a call sounds bad for a few seconds. To ask
for it at once, turn the knob while the call plays: the screen says **Looking for a better cell**. The radio has one
receiver, so a moment of the call (about 100 ms a neighbor cell) is lost while it measures. With no better cell it
goes back to the call.

**The cleaner cell.** Two cells may arrive equally strong and one of them be received worse: interference, echoes. When
more than 6 % of this cell's blocks fail for a minute or so and a neighbor is no more than 3 dB weaker, the radio tries
that one and stays on it while it is the cleaner of the two. It remembers for half an hour how the cells it left were
received, so it doesn't go back and forth. It never does this during a call.

**Staying on one cell.** In some networks each cell carries different calls, and moving to a stronger one loses those
you want. In the options, turn **Change cell** off: the radio stays on this cell whatever the neighbors' levels, which
the screen goes on showing. Calls are still followed to their carrier and back. When the cell is lost the radio waits
for it, without searching by itself; **Search** still does when you ask. A call that sounds bad isn't changed
either. To go to another cell, type its frequency.

## Encrypted networks

A network that encrypts its air interface (TEA1, TEA2 or TEA3) is heard with its key, if you have it: nothing here finds
one. The key is 20 hexadecimal digits (10 bytes: the cell's SCK or CCK).

**On the radio**, while it receives the network: **OK > Encryption key**.

| Key | |
|---|---|
| **0**-**9** | Type a digit |
| **Up** / **Down** or the knob | Change the last digit typed, through 0-9 and A-F: **9** and one up is A, **0** and one down is F |
| **#** | The cipher: TEA1, TEA2, TEA3 |
| **Back** | Take the last digit away |
| **OK** | Save, with the 20 digits typed |

The key is saved for the network on the screen, in place of the one it had. The **Encryption** row says what the radio
makes of it: **Key TEA2** (or 1, 3), and **Wrong key** once what it decrypts makes no sense, which takes some traffic.
The radio never shows a saved key. **Delete key**, **OK** twice, removes it.

**In the web Codeplug Editor**: **Systems**, add a **TETRA** system with the network's **MCC** and **MNC**, then **Add
key** with the cipher (1, 2 or 3) and the key, and write the codeplug to the radio. A key typed on the radio is there
too, to change or delete.

The radio picks the key by the network it receives, up to 8 systems of all kinds. Direct mode encryption isn't there
yet. Not tried on an encrypted network on the air yet.

## Channels

A channel can be a TETRA one, in any zone beside FM and DMR: in the channel editor press **OK** on **Mode** until it
says **TETRA TMO** (a network's carrier) or **TETRA DMO** (direct mode) and set the RX frequency, or pick the mode in
the web Codeplug Editor. The channel's screen shows the carrier, the group talking and who. It hears the groups marked
in **Tools > TETRA**; opened on such a channel, the tool works on what the channel receives, and on closing it the
channel is as stored.

A network channel doesn't search for another network, but follows calls and cells as below. TETRA channels only receive;
scan and dual watch leave them out. Not tried on the air yet.

A codeplug from lyra XE1POC's firmware: its direct mode channels work here, its network channels don't (the number it
uses for them is POCSAG here).

## Networks

The radio looks for a network by itself: the cells it used last, then the whole band (about 25 seconds for 5 MHz). Then
it moves between cells as the network says. Under **OK > Search**:

| Row | Does |
|---|---|
| Search now | Looks again |
| Automatic | On: searches when TETRA opens and when the network is lost |
| From the VFO | Last cell: opening from the VFO goes to the last cell heard (or the last direct mode channel). VFO freq.: to the VFO's frequency. A frequency can be typed either way |
| Band | The band to search, by frequency: the base stations' bands (where the networks are) and the terminals' (380-390, 410-420, 450-460 and 870-876 MHz: direct mode and the terminals' side of calls). 380-400 MHz is there without any setting, on a radio whose receive reaches it. 870-876 and 915-921 MHz need **RX past bands** on a radio whose receive reaches them ([feature matrix](../feature-matrix.md)). **All**, after the bands: every band the radio receives, one after another, until a network answers (the network search skips the terminals' bands) (a few minutes round them all, so pick the band where you know it) |
| List the networks | Every network in the band (with All, in every band) with its level; OK on one goes to it |

A frequency you type or recall is kept: it doesn't search by itself until a cell was received there. The search steps
25 kHz and also tries 6.25 and 12.5 kHz either side of a strong channel, so carriers off the grid are found too.

## Direct mode

**OK > Mode** changes between network and direct. **Scan** goes round the direct mode memories or the band and stays on a
call until 4 seconds after it. Up or Down goes on.

## Memories

**OK > Memories**: 16, each with a name, the frequency, the mode and the marked groups. OK on an empty one saves what
is on now; on a stored one, goes to it. **#** renames, replaces or deletes.

The web Codeplug Editor has them too, on its **TETRA** tab: name, frequency, mode, and the groups (the pencil of a row).

## Groups and private calls

**OK > Groups** is the list of this network's groups. Every group heard goes there a few seconds later and stays, also
after the radio is switched off, until you delete it. It holds 256, of all networks together; when it is full the radio says so and adds no
more. Those neither marked nor heard
since TETRA was opened are dim.

- **OK** marks a group or unmarks it: an unmarked one stays in the list. Up to 48 can be marked.
- The number between brackets is its place: **a call of a group higher in the list cuts in on one of a lower group**, and
  the lower one is heard again after it. Hold OK to move a marked group one place up. A call on another carrier cuts in
  only when it is announced on the one being heard.
- **Hear**, the first row, chooses between all groups and the marked ones. It never changes the marks.
- **Add group**, or just digits, adds one by number, marked. One typed before it was heard shows on every network.
- **#** opens the group's page: its **Name** (12 characters, also shown while it talks), **One place up**, **Delete**,
  and two for the whole list, **Unmark all** and **Empty the list**. The last three ask for a second OK. A deleted group
  comes back, without its name, when it is heard again.

In direct mode the list shows the groups of every network, and **Empty the list** empties all of it.

The site's **Tools > What your radio heard** page reads the list over the cable, to name, add and delete groups with a
keyboard, and writes it back.

Opening a memory marks the memory's groups instead of yours, which stay in the list. One saved without groups leaves
your marks as they are. Private calls are off until turned on.

Encrypted calls can't be heard without the network's key, and the radio never waits on one: a clear call to hear plays
meanwhile. **Encrypted calls** in the options, **Hide**, keeps them off the screen but for a small line; **Show** is how
it starts.
