# Updates come from GitHub releases over HTTPS

Status: accepted

Context: trainers are in users' hands and the bench-era rule in `HANDOVER.md`
was serial flashing only: an HTTP update leaves the old image running when the
transfer fails late, USB serial always works, and a board with a bad image is
recovered over the cable. The framework already carries a GitHub download
update path (`FT_DOWNLOAD_FIRMWARE`, `POST /rest/downloadUpdate`) and a manual
upload path (`FT_UPLOAD_FIRMWARE=1`), but the download path is switched off,
there are no releases, and the UI matches any `.bin` with the board name —
including the merged `webflash` image, which must not be used as an update.

We decided: releases live on `ShinyRubberry/Deepthroat-Trainer-SvelteKit` and
are created by hand with a tag matching `APP_VERSION`. A workflow on
`release: published` builds both envs from the tag and attaches, per board, the
OTA image with its `.md5` plus the webflash image. The device offers an update
only for a newer stable release and only to an admin, blocks it during an
active session and without adequate power, and flashes the OTA image after one
confirmation. Serial flashing stays the development and recovery path. We rely
on HTTPS and the ESP image header check; no signature, remote `.md5` check or
automatic rollback.

Considered options:

- **Keep serial only** — rejected: users have no serial connection to the device.
- **Pipeline injects `APP_VERSION` from the tag** — rejected: the reported
  version could drift from the file; a pipeline check that tag and
  `APP_VERSION` agree is simpler.
- **Offer every release including older and prerelease ones** — rejected:
  downgrades and prereleases belong to manual upload, not the default update.
- **Device polls and installs unattended** — rejected: an update needs the
  admin's confirmation and idle device, and an unattended bad image is harder
  to diagnose.

Consequences:

- `FT_DOWNLOAD_FIRMWARE=1`; the UI repo pointer changes to the fork.
- The release workflow builds `amoled-132` and `amoled-175` and uploads the
  images to the release that triggered it.
- Asset selection in the UI picks the OTA image only and never `_webflash.bin`.
- A flashed image that fails to boot still needs a USB serial flash to recover.
