<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->

# OOK remote controls

On radios with `CONFIG_OOK` ([radios](23-radios.md)) the radio can stand in for a simple 433 MHz remote: a garage
door, a lamp or a relay that uses a fixed code (EV1527, PT2262 or a plain binary code). Rolling-code remotes can't be
copied this way.

## Store a code

1. Open **Tools > OOK remote**.
2. Press OK on an empty memory, or **#** on a stored one, to edit it.
3. Set:
   - **Name**: up to 8 characters.
   - **Frequency**: OK steps through the remote frequencies the radio can transmit on.
   - **Protocol**: EV1527, PT2262 or Binary (Binary also has **Bits**, 1 to 32).
   - **Chip (us)**: the length of the shortest pulse, usually 300 to 450 µs.
   - **Code**: 0 and 1 set the bit under the cursor and move on (2 sets F on PT2262); Up and Down move.
4. Choose **Save**. **Delete** removes a stored memory.

To find a remote's code, record it with an SDR and read the pulses: a long pulse then a short gap is 1, a short pulse
then a long gap is 0.

## Send

Press OK on a memory: the list says PTT sends it. Hold PTT to send. The radio uses its lowest power and stops after
10 seconds; release PTT to send again. Leaving the screen gives PTT back to the channel.

## Send at a time of day

On radios with the clock ([radios](23-radios.md)) a memory has two timers, say one to turn a lamp on and one to turn it
off:

1. Set **Tools > Clock** once. **FM radio** and **Pager** set it by themselves where a station or the network sends the
   time.
2. Hold OK on a saved memory and open **Timer 1** or **Timer 2**.
3. Type the **Time** as four digits, pick the **Days** (once, every day, Monday to Friday, Saturday and Sunday) and the
   **Length** of the send (1, 2, 5 or 10 s). Back keeps it.

The radio must be on. It transmits by itself at that time, on the lowest power, so leave the antenna on. It never cuts a
call short: it waits until the channel is quiet, up to 10 minutes. While it scans or is a hotspot it sends nothing. If
one button both turns the lamp on and off, the radio can't know which one it did.

Short-range devices have power and duty-cycle limits that depend on the country. Even the radio's lowest power can be
above them: keep sends short.
