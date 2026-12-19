# Retro Apps Mall

An offline software storefront for Windows XP computers. Run the mall on a
modern Linux server, then browse the same catalog from an old web browser or
a native Windows desktop app. The server and client share one catalog, so
adding a title does not require a new client build.

| Part | What it does |
| --- | --- |
| [Linux server](server/) | Serves an HTML 4 storefront, a read-only XML catalog and allowlisted downloads over an isolated LAN. Python standard library only. |
| [Native XP client](client/) | Compiled 32-bit Win32 GUI with real Windows common controls, categories, search, a Downloaded shelf and a web-store fallback. It saves files to **My Documents → Retro Apps Downloads**; it never installs or runs them. |
| [Publisher tools](tools/) | Stage the example installers from their publishers on a modern host, or publish the exact portable mall client into an existing mall. No public upload endpoint. |

**[Download the portable XP x86 client (0.3.0)](downloads/RetroAppsMall-0.3.0-XP-x86.zip)**

## Set up the server

1. Use a modern Linux host with Python 3.8 or later and a network interface on
   the isolated retro switch. Keep XP offline from the public Internet.
2. From the repo root, run `python3 server/mall.py --verify`. The two sample
   apps are initially placeholders because no external installers are included.
   Optionally run `python3 server/stage.py` on a modern Internet-connected
   machine to fetch and verify them, then transfer the staged `server/`
   folder to the Linux host. You can also import original installers with
   `python3 server/stage.py /path/to/downloads`.
3. On Linux, run the storefront in a terminal the first time:

   ```sh
   python3 server/mall.py --bind 192.168.77.1 --allow 192.168.77.0/24 --port 8080
   ```

   Substitute your own isolated IPv4 address and subnet if they differ. The
   supplied [systemd setup](server/install.sh) is for the included
   `br-retro` / `192.168.77.1/24` example. For that exact layout, run
   `cd server && sudo sh install.sh`; it installs under `/srv/retro-apps-mall`
   and starts the service at boot. If adapting it, keep the bind and allowed
   subnet restricted to the retro LAN.

On XP, visit `http://192.168.77.1:8080/` using the example IP. Do not expose
the server to the Internet or place sensitive files in this catalog. HTTP is
intentionally plain for old browsers on the isolated link.

## Run or build the client

Extract the ZIP, copy `RetroAppsMall.exe` to the XP desktop and open it.
The binary targets XP SP3 x86 and the example host above. For a different
host, edit `HOST`, `PORT`, and `STORE_URL` in [mall.c](client/mall.c), and
rebuild with the i686 MinGW-w64 MSVCRT compiler, binutils and headers:

```sh
sh client/build.sh
```

No HTA, browser engine, Java, or .NET is used by the EXE. The browser only
opens if you choose **Web Store**. The binary is unsigned. Its XP executable
headers, Common Controls v6 manifest and system DLL imports were checked.
The C reader was tested against the server's actual catalog. A physical XP
launch is not yet recorded; this is an early release.

## Grow the catalog

Copy a trusted, appropriately licensed installer to the server's
`site/downloads/` folder, add metadata and its SHA-256 to
`site/catalog.json`, and run `python3 mall.py --verify` from the server
folder. Restart the server to publish changes. The storefront only offers
listed files whose digest matches. The XP client downloads from the fixed LAN
server and won't overwrite saved installers.

To list the portable client on the mall itself, see
[the publisher instructions](tools/README.md).

## License

The original code, project artwork, documentation and compiled client are
under the [MIT License](LICENSE). The reference entries for 7-Zip and DOSBox
point to their upstream projects; third-party installers and their licenses
are separate and are not included in this repository. Windows and the names
of other products belong to their respective owners.

## Verify locally

Run `python3 tests/smoke.py` with Python and a C compiler. It tests both
HTTP routes and the C catalog reader using synthetic download files, and
checks the packaged EXE format and embedded theme manifest. It does not
replace a real Windows XP test.
