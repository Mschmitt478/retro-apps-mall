# Publish a download on Retro Apps Mall

On the R210, use the extracted repository's top-level **downloads/** folder
as your staging area. Copy in a trusted installer or archive you have permission
to share. From the repository root, pass one filename:

```sh
printf '%s\n' 'MyTool.exe' | sudo python3 tools/publish.py
# Or pass the filename directly and optionally supply listing details:
sudo python3 tools/publish.py MyTool.exe --name "My Tool" --version 1.0 --year 2005 --category Utilities
```

Use the exact filename, not a path. Rename files with spaces before publishing.
The publisher copies the file, computes its SHA-256, adds it to the catalog,
and verifies both the listing and downloaded bytes after restarting the service.
It never runs the file. It refuses to overwrite a different file or entry with
the same filename; repeat runs with the same content leave the listing alone.
Use `--help` for all metadata options. This uses the default LAN address and
systemd install; no server reinstall is needed.

## Publish the bundled portable XP client

```sh
printf '%s\n' 'RetroAppsMall-0.3.0-XP-x86.zip' | sudo python3 tools/publish.py
```

This specific ZIP is handled automatically: the publisher extracts the known
EXE, checks its pinned SHA-256, and lists it under **Mall Tools**. Other ZIPs
are published as-is. On XP, refresh the storefront and save the EXE locally;
no client installer is required.
