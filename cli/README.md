# UniVPN CLI for Linux

Run the bundled UniVPN client in a headless Docker container. This CLI supports the SSL VPN **certificate challenge** form with one PKCS#12 certificate and a VPN login password. The certificate supplies the user identity. Username-only login, MFA and other interactive prompts are unsupported.

The desktop launcher and the CLI run separately. Each local user gets one CLI profile and one container. Only commands running inside the container use the tunnel.

## Install and configure

Use an x86-64 Linux host with Docker Engine, Bash, GNU tar, and /dev/net/tun. The container needs NET_ADMIN. Run these commands from the repository root as a user with Docker access.

```sh
./cli/build
sudo install -m 755 cli/vpn /usr/local/bin/univpn-cli
```

Obtain the gateway's **leaf certificate SHA-256 fingerprint** from your VPN administrator. The CLI accepts 64 hex digits with optional colons. This build suppresses the client's server certificate warning (patch 4). The CLI checks the fingerprint in a separate TLS connection before launching the client. That check cannot verify the subsequent VPN connection itself.

Use a PKCS#12 file containing a private key with an empty file password. The VPN login password is separate. Store the certificate outside the checkout, on a filesystem that enforces mode 600 or 400.

```sh
chmod 600 "$HOME/client.p12"
read -r -p "Trusted gateway SHA-256 fingerprint: " fingerprint
univpn-cli configure --gateway vpn.example.org --port 443 \
    --certificate "$HOME/client.p12" --fingerprint "$fingerprint"
univpn-cli check
univpn-cli connect
```

Replace the example hostname and file path. The port defaults to 443. Configuration is saved to `~/.config/univpn-cli/config` (or under `$XDG_CONFIG_HOME`). The file contains the certificate path, host, port and fingerprint. The certificate is mounted read-only at runtime. The build script excludes profiles, certificates, logs and desktop settings from the Docker build context.

## Commands

| Command | Behavior |
| --- | --- |
| `univpn-cli check` | Check the gateway and certificate and stop at the password prompt. An active session is left alone. |
| `univpn-cli connect` | Prompt without echoing the password or resume automatic login if enabled. |
| `univpn-cli connect --password-stdin` | Read one password line from a pipe, for example from a secret manager. |
| `univpn-cli status` | Exit successfully when the client reports a connection and the tunnel has an IPv4 address. |
| `univpn-cli exec ip route` | Inspect routes inside the VPN. Replace `ip route` with another command as needed. |
| `univpn-cli shell` | Open an interactive shell inside the container. |
| `univpn-cli disconnect` | Log out, remove the container and pause automatic login until the next connect or reboot. |

The launcher sends the password over a private FIFO and disables the client's save-password option. The session profile and logs live on tmpfs. Closing SSH leaves the container running. Disconnecting deletes the container's files. To change gateways, disconnect before configuring the new profile. If using cached login, update the credential before resuming.

## Optional boot login and automatic reconnect

These systemd units use the default configuration directory under the selected user's home. They require a system Docker installation with the docker group, systemd with encrypted credential support and the CLI installed as above.

```sh
sudo install -Dm755 cli/auto/univpn-maintain /usr/local/libexec/univpn-maintain
sudo install -Dm755 cli/auto/univpn-cache-password /usr/local/sbin/univpn-cache-password
sudo install -m644 cli/auto/univpn-autoconnect@.{service,timer} /etc/systemd/system/
sudo systemctl daemon-reload
sudo univpn-cache-password "$USER"
sudo systemctl enable --now "univpn-autoconnect@$USER.timer"
```

The timer checks the connection about every 15 seconds. It adopts an active session, replaces stale containers, and backs off to five minutes between attempts after network failures. A rejected login or a fingerprint mismatch blocks further automatic attempts for the current boot. Check `sudo journalctl -u "univpn-autoconnect@$USER.service" -n 30`. After verifying the gateway and configuration, rerun the password helper to update the credential and clear the block.

When no new packets have arrived, the monitor checks the client process. To check reachability instead, put an IPv4 address and TCP port of a reliable service **inside your VPN** on one line in `~/.config/univpn-cli/probe`, separated by a space. The monitor checks the route before connecting and retries login after three consecutive probe failures. Remove the file to restore the process check.

The password helper stores a root-only encrypted credential under `/etc/credstore.encrypted/`. The systemd host key can decrypt it. Anyone with the host key and the encrypted file can recover the password. The service receives the decrypted credential for each check. To disable automatic login and delete the cache, run the following commands.

```sh
sudo systemctl disable --now "univpn-autoconnect@$USER.timer"
sudo systemctl stop "univpn-autoconnect@$USER.service"
sudo rm -f "/etc/credstore.encrypted/univpn-password-$USER"
univpn-cli disconnect
```

Run `./cli/test` for offline launcher and reconnect tests. They use a simulated Docker command and temporary data.
