# fceuX 1.2.0 private rooms

fceuX 1.2.0 - Private Room NetPlay

Host: NetPlay > Host Private Room. Share the displayed host IP, TCP port
(default 4046), and passphrase privately. A fresh passphrase is offered for
each room; it is not saved in settings.

Join: NetPlay > Join Private Room. Enter the host IP, port and passphrase.
The default name is Player 2. No Windows account or computer name is used.
The host defaults to Player 1 and the guest to Player 2; each player uses
their own local Player 1 controls.

You can connect with no game loaded. Load the same NES game locally on each
computer, then the host selects NetPlay > Start Game or Start Game in Host
Status. Different games stay in the connected lobby until they match.

Use Close Room / Leave Room in NetPlay or its status window to end a room.
Closing the emulator releases its room and sockets too. Hide only hides the
status window. A guest can leave and reconnect to the same host. Host soft
reset and state resync send state, never ROM files.

Both computers need this version (private protocol 4). Private rooms use the
same encryption primitives as GenX: Windows CNG PBKDF2-SHA256 and AES-256-GCM,
fresh salts and directional counters. No public room directory is contacted.
Internet play needs a reachable host IP with TCP forwarding, or a private VPN.
No router, firewall, Defender setting or exclusion is changed automatically.

Rebuilt in a separate directory from the saved 1.1.0 source. Emulator test
automation is removed from the release source, not enabled by an environment
variable or compiled into this executable. Validation used a separate Qt
offscreen helper through the standard Lua API, without desktop input.

This is a version-label update of the tested private-room rebuild previously
labeled 1.2.1. Netplay code and private protocol 4 are unchanged. The full
functional suites and 18,000-frame session are recorded against that prior
binary. This exact 1.2.0 executable passed a fresh offscreen check: IP/passphrase
connection before a game, matching-game start, 600 synchronized frames with
both players' input, room closure, clean exit, and --version reporting 1.2.0.
Defender scans before and after this check found no threats. Network play uses
gamepads; other peripherals remain available offline. Physical two-PC/WAN
play was not tested. The earlier withdrawn 1.2.0 candidate was a different
build; no quarantined executable was restored.

Executable SHA256:
2428dbdb44126f5e3f72156c4845bcc94deeae6e757e9edbdb9c9183d8d79147

See the separate fceuX-v1.2.0-validation.json/.txt for exact tests, checkpoint
hashes, current Defender scans, and their limits. Earlier 1.2.0 detection details
are historical and are not a classification of this file. Antivirus results
describe the recorded scans, not a guarantee about future vendor definitions.
