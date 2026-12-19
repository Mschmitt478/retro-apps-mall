# Publish the mall client on the mall

Use this only with an existing default systemd install of Retro Apps Mall.
It checks the **0.3.0** EXE's SHA-256, adds it to the **Mall Tools** shelf,
restarts the service if anything changed, and verifies the actual download.

1. Download and extract the [portable client ZIP](../downloads/RetroAppsMall-0.3.0-XP-x86.zip)
   on a modern computer. Rename `RetroAppsMall.exe` to `RetroAppsMall-0.3.exe`.
2. Copy the renamed EXE and `publish.py` into the same folder on the Linux host.
3. From that folder, run `sudo python3 publish.py`.
4. From XP, open the mall in your browser, select **Mall Tools** and save the
   EXE locally. No install is required on XP.

This helper is tied to the distributed binary and the default LAN address.
For a different build or host, use the ordinary catalog procedure instead.
