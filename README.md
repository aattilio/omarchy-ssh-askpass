# Omarchy SSH Passphrase

`omarchy-ssh-askpass` is a small Qt Quick prompt for SSH key passphrases. OpenSSH can invoke it through `SSH_ASKPASS`; it writes the accepted passphrase to standard output for its caller, clears its mutable buffers, and exits nonzero when the prompt is dismissed.

The prompt follows Omarchy's current theme and language. The package also installs `omarchy-ssh-agent.service`, a per-user OpenSSH agent that listens on `$XDG_RUNTIME_DIR/omarchy/ssh-agent`. Omarchy configures `SSH_AUTH_SOCK` for applications and enables the service from its SSH-agent setup command. The service uses the user's runtime directory and does not run as root.

The agent unit has no Linux capabilities, accepts local Unix-socket connections only, and runs with a read-only home and system filesystem. The passphrase prompt treats caller-provided prompt text as plain text and maps Hyprland's pixel radius to Qt's supported shape scale.

Build and test from this repository's root:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```
