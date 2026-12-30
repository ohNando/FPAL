# GNOME login and lock screen

`sudo` and `su` work through `pam_fpal.so` alone. GNOME's login and lock screens need one more piece: before they offer a fingerprint, GNOME Shell asks the D-Bus service `net.reactivated.Fprint` (normally `fprintd`) whether a reader exists. With `fprintd` masked nobody answers, so GNOME never shows the option.

`fpald` is that answer. It is a small service that tells GNOME "there is one press-type reader" and nothing else.

## What GNOME actually asks

Read from GNOME Shell 50's own source; GNOME 51 behaves the same (`js/gdm/util.js`):

1. `Manager.GetDefaultDevice()` on `/net/reactivated/Fprint/Manager`.
2. The `scan-type` property of the device it returns (`press` or `swipe`).

`NoSuchDevice` or a missing service means "no reader": the shell stays quiet. If a reader is reported, the shell starts the PAM service `gdm-fingerprint`, which includes `fingerprint-auth`, and the `custom/fpal` authselect profile already points that at `pam_fpal.so`. So the verification never goes through D-Bus and `fpald` never opens the sensor.

### GNOME 51 (Fedora 45)

Checked on the same Zenbook after the upgrade to Fedora 45 (GNOME Shell and GDM 51.2): the lock screen accepted the fingerprint through `gdm-fingerprint` and `pam_fpal.so`, with nothing changed on the FPAL side. What is different there:

- The login screen looks new: a password field with "(or place finger on reader)" under it and "Unlock with fingerprint" in a corner. Both texts come from GNOME, which shows them because `fpald` reports a reader.
- GDM's PAM files moved from `/etc/pam.d/` to `/usr/lib/pam.d/`. PAM reads both places, and `gdm-fingerprint` still includes `fingerprint-auth`, so the chain to `pam_fpal.so` is the same. FPAL never reads or changes the GDM files.
- GDM has a new `gdm-switchable-auth` service. In authselect's `local` profile, which `custom/fpal` is copied from, `switchable-auth` is only a placeholder that answers "not available", so GNOME uses the separate password and fingerprint services as before.
- GDM uses `oo7` instead of GNOME Keyring. A fingerprint login still gives no password to unlock the keyring with (see below).
- A `custom/fpal` profile made on Fedora 44 (authselect 1.7) keeps working with authselect 1.8. It differs from the new base profile only in the `systemd-homed` lines and the group-merging option of `nsswitch.conf`, which matter only if those features are turned on.

| Method / property | `fpald` answers |
|---|---|
| `Manager.GetDefaultDevice`, `GetDevices` | the device, or `NoSuchDevice` when no sensor is plugged in |
| `Device` properties `name`, `scan-type`, `num-enroll-stages` | `FPAL`, `press`, `-1` |
| `Properties`, `Introspectable`, `Peer.Ping` | standard answers |
| `Claim`, `Verify*`, `Enroll*`, `DeleteEnrolledFingers*` | `NotSupported` |
| `ListEnrolledFingers` | `NoEnrolledPrints` |

The delete methods are refused on purpose: deleting is done with `fpal delete`, in a build made for it.

## Installing

With the RPM everything is in place; `fpal setup` starts the service and switches the PAM profile:

```sh
sudo fpal setup
fpal status          # "GNOME screens: fpald announces the sensor"
```

From a checkout, install just the service first:

```sh
make
sudo make install                  # includes fpald, its systemd unit and the bus policy
sudo fpal setup
```

The script reloads the bus (so it reads the policy file), enables `fpald.service` and masks `fprintd` so the two never fight over the bus name. Only one of them can own `net.reactivated.Fprint`; if `fprintd` is running, `fpald` exits with status 3 and is not restarted.

Check it:

```sh
systemctl status fpald
busctl introspect net.reactivated.Fprint /net/reactivated/Fprint/Device/0
busctl get-property net.reactivated.Fprint /net/reactivated/Fprint/Device/0 \
    net.reactivated.Fprint.Device scan-type          # s "press"
```

Then lock the screen (Super+L). The password box should show a fingerprint hint; touch the sensor to unlock. The password keeps working.

To undo it: `sudo fpal setup --revert` (stops `fpald`, unmasks `fprintd`).

## Troubleshooting

| Symptom | Cause and fix |
|---|---|
| No fingerprint hint on the lock screen | `systemctl status fpald`; `journalctl -u fpald`. Log out once so the shell asks again. |
| `fpald` fails with "cannot own net.reactivated.Fprint" | `fprintd` is running: `sudo systemctl mask --now fprintd` |
| `fpald` starts but `busctl` says access denied | The bus has not read the policy: `sudo systemctl reload dbus` |
| Works as root only / no AVC in logs expected | `sudo ausearch -m avc -ts recent` shows SELinux denials |
| Hint appears but the finger is not accepted | The PAM side: see [pam.md](pam.md), try `sudo -k; sudo true` |

## Limits

- GNOME's "Fingerprint Login" page in Settings cannot enrol: it needs `Claim` and `EnrollStart`. Enrol in Windows Hello and run `fpal bind`.
- A fingerprint login does not unlock the keyring (GNOME Keyring, or `oo7` on Fedora 45), as with `fprintd`.
