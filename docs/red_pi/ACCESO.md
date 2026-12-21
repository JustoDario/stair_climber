# How to log in to Calleja's Raspberry Pi (new members and their agents)

Step-by-step guide to SSH into the robot's Pi (`calleja`) from your own laptop, from any network. It is written so that
a person or their AI agent (Claude, Codex...) can follow it. The steps marked **[person]** need the person (a browser
or a piece of data only they have); the agent can run the rest.

Context: the Pi is on Justo's private Tailscale network (node `calleja`, 100.78.83.15) and you log in as `root`.
Network details in [README.md](README.md).

## 1. Accept the Pi in Tailscale **[person]**

Justo has shared the `calleja` machine with your email. Find the Tailscale invitation email and accept it with that
same email (create the Tailscale account if you do not have one).

## 2. Install Tailscale on the laptop

Linux (Ubuntu):

```bash
curl -fsSL https://tailscale.com/install.sh | sh
sudo tailscale up            # opens a link: log in with the account from step 1 [person]
tailscale status | grep calleja   # calleja (100.78.83.15) must show up
```

Windows/macOS: install from https://tailscale.com/download and log in with the same account.

If `calleja` does not appear in `tailscale status`, the invitation has not been accepted or you logged in with another
account.

## 3. Create your SSH key and send it to Justo

```bash
test -f ~/.ssh/id_ed25519 || ssh-keygen -t ed25519 -N "" -f ~/.ssh/id_ed25519 -C "<your name>-calleja"
cat ~/.ssh/id_ed25519.pub
```

**[person]** Send Justo the line it prints (`ssh-ed25519 AAAA... <your name>-calleja`). It is the public part: it can
be sent over chat. **Never** send `~/.ssh/id_ed25519` (without `.pub`).

Justo (or their agent), from a laptop that already has access, adds it like this:

```bash
ssh root@calleja 'cat >> /root/.ssh/authorized_keys' <<< 'ssh-ed25519 AAAA... <name>-calleja'
```

## 4. Log in

```bash
ssh -o StrictHostKeyChecking=accept-new root@calleja 'hostname; calleja status'
```

It must print `calleja` and the robot state. Then:

```bash
ssh root@calleja             # terminal on the Pi
ssh -X root@calleja          # with windows (servo calibration GUI); on Windows, better from WSL
```

If `calleja` does not resolve, use the IP: `ssh root@100.78.83.15`. On the same network as the Pi (workshop),
`ssh root@calleja.local` also works, without Tailscale.

## 5. Before doing anything on the Pi (mandatory, also for agents)

Several people and agents use the Pi at once, and it only has 1 GB of RAM. When you log in:

```bash
cat /root/CLAUDE.md          # Pi rules: read them in full
calleja busy                 # "la Pi está libre" (free) or what is running and whose it is
export CALLEJA_WHO="<your name> (<task>)"
```

- The robot is only started with `calleja start|stop`; building is only done with `calleja build <package>`. No
  `ros2 launch ... robot.launch.py` or `colcon build` by hand.
- If `calleja busy` says it is busy, do not launch anything that clashes: wait or ask whoever launched it.
- Do not change the Pi's network, users or SSH configuration.

## Troubleshooting

| Symptom | Cause and fix |
|---|---|
| `Permission denied (publickey)` | Your key is not on the Pi yet (step 3), or you are using another key: `ssh -i ~/.ssh/id_ed25519 root@calleja` |
| `Could not resolve hostname calleja` | Tailscale is not up (`sudo tailscale up`) or you cannot see the machine (step 1) |
| It hangs while connecting | The Pi is off or offline. Ask Justo; the Pi takes ≈ 1.5 min to come back after power-on |
| `WARNING: REMOTE HOST IDENTIFICATION HAS CHANGED` | The Pi was reinstalled. Tell Justo before deleting the line in `~/.ssh/known_hosts` |
