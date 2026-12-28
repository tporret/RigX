# Plugin library and DAW recall

Standalone RigX and RigX VST3 use the same per-user library. On Windows
the plugin catalog is in %APPDATA%\RigX\Plugins-v1.xml. Folders.xml in the
same directory stores folder choices separately. The host session does not
contain the computer's plugin catalog or change the user's search paths.

- **Scan FX** searches the starter pack, supported system locations and
  custom plugin folders. RigX compares cached file timestamps, sizes and
  bundle metadata before inspecting changed plugins.
- **…** beside Scan FX adds trusted plugin folders, removes a folder from
  discovery or forces a full rescan. Adding or removing a folder refreshes
  the list. Removing a folder leaves its files untouched. Only scan folders
  you trust. Discovery may load third-party code.
- **Folder…** selects the library of .rigx presets, captures and IRs.
- **NAM Capture Loader** runs .nam files directly through the built-in
  engine. A separately installed NAM plugin may also appear in the list.

Startup reads cached descriptions and the current control manifests. If the
catalog is corrupt, run Scan FX again. Already open instances can refresh
their own list with Scan FX. The two applications share the on-disk cache,
not a live browser session.

## Session recall

New DAW saves use the same schema as .rigx files, including routing, native
settings, hosted patch data, model and IR references, bypass, Jam settings
and looper configuration. Audio files, models, recorded loops and live
transport are not embedded. The host must provide a valid sample rate and
block size before recall. Legacy topology-only sessions cannot reconstruct
patches or effects that were never stored.

A missing plugin is shown as a pass-through slot. Its original patch and
parameters survive saving. Reinstall it at the original location, then run
Scan FX to retry. If the identifier changed after moving or upgrading a
plugin, RigX does not silently substitute another plugin.

Host requests for state from worker threads are marshalled to the message
thread. If a host blocks that thread for two seconds during save, RigX uses
the last completed state if available and logs the timeout. Keep a .rigx
backup for sessions that need to move between computers.
