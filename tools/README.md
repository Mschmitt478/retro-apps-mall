# Publish a download on Retro Apps Mall

On the R210, use the extracted repository's top-level **downloads/** folder
as your staging area. Copy in a trusted installer or archive you have permission
to share. From the repository root, pass one filename:

```sh
sudo python3 tools/publish.py MyTool.exe
# Optional: supply listing details on the first publish:
sudo python3 tools/publish.py MyTool.exe --name "My Tool" --version 1.0 --year 2005 --category Utilities
```

Use the exact filename, not a path. Rename files with spaces before publishing.
For listings shared with the native XP client, use an `.exe`, `.msi`, `.zip`,
or `.7z` filename and keep the download at or below 512 MiB. Other file
extensions can make the native client reject the catalog even if the website
works. Put loose manuals or disk images in a ZIP for the native client.
The publisher copies the file, computes its SHA-256, adds it to the catalog,
and verifies both the listing and downloaded bytes after restarting the service.
It never runs the file. It refuses to overwrite a different file or entry with
the same filename; repeat runs with the same content leave the listing alone.
Use `--help` for all metadata options. This uses the default LAN address and
systemd install; no server reinstall is needed.

For scripts, piping one filename on stdin still works:

```sh
printf '%s\n' 'MyTool.exe' | sudo python3 tools/publish.py
```

## Publish the bundled portable XP client

```sh
sudo python3 tools/publish.py RetroAppsMall-0.3.0-XP-x86.zip
```

This specific ZIP is handled automatically: the publisher extracts the known
EXE, checks its pinned SHA-256, and lists it under **Mall Tools**. Other ZIPs
are published as-is. On XP, refresh the storefront and save the EXE locally;
no client installer is required.
