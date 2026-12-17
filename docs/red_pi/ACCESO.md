# Cómo entrar en la Raspberry Pi de Calleja (nuevos integrantes y sus agentes)

Guía paso a paso para entrar por SSH en la Pi del robot (`calleja`) desde un portátil propio, desde cualquier red. Está
escrita para que la siga una persona o su agente de IA (Claude, Codex...). Los pasos marcados **[persona]** necesitan
a la persona (navegador o un dato que solo tiene ella); el resto lo puede ejecutar el agente.

Contexto: la Pi está en la red privada de Tailscale de Justo (nodo `calleja`, 100.78.83.15) y se entra como `root`.
Detalle de la red en [README.md](README.md).

## 1. Aceptar la Pi en Tailscale **[persona]**

Justo ha compartido la máquina `calleja` con tu correo. Busca el correo de invitación de Tailscale y acéptalo con
ese mismo correo (crea la cuenta de Tailscale si no la tienes).

## 2. Instalar Tailscale en el portátil

Linux (Ubuntu):

```bash
curl -fsSL https://tailscale.com/install.sh | sh
sudo tailscale up            # abre un enlace: inicia sesión con la cuenta del paso 1 [persona]
tailscale status | grep calleja   # tiene que salir calleja (100.78.83.15)
```

Windows/macOS: instalar desde https://tailscale.com/download e iniciar sesión con la misma cuenta.

Si `calleja` no sale en `tailscale status`, la invitación no está aceptada o has iniciado sesión con otra cuenta.

## 3. Crear tu llave SSH y mandársela a Justo

```bash
test -f ~/.ssh/id_ed25519 || ssh-keygen -t ed25519 -N "" -f ~/.ssh/id_ed25519 -C "<tu nombre>-calleja"
cat ~/.ssh/id_ed25519.pub
```

**[persona]** Manda a Justo la línea que imprime (`ssh-ed25519 AAAA... <tu nombre>-calleja`). Es la parte pública: se
puede mandar por chat. **Nunca** mandes `~/.ssh/id_ed25519` (sin `.pub`).

Justo (o su agente), desde un portátil que ya entra, la añade así:

```bash
ssh root@calleja 'cat >> /root/.ssh/authorized_keys' <<< 'ssh-ed25519 AAAA... <nombre>-calleja'
```

## 4. Entrar

```bash
ssh -o StrictHostKeyChecking=accept-new root@calleja 'hostname; calleja status'
```

Tiene que imprimir `calleja` y el estado del robot. Después:

```bash
ssh root@calleja             # terminal en la Pi
ssh -X root@calleja          # con ventanas (GUI de calibración de servos); en Windows, mejor desde WSL
```

Si `calleja` no resuelve, usa la IP: `ssh root@100.78.83.15`. En la misma red que la Pi (taller) también vale
`ssh root@calleja.local`, sin Tailscale.

## 5. Antes de hacer nada en la Pi (obligatorio, también para agentes)

La Pi la usan varias personas y agentes a la vez y solo tiene 1 GB de RAM. Al entrar:

```bash
cat /root/CLAUDE.md          # reglas de la Pi: léelas enteras
calleja busy                 # "la Pi está libre" o qué está en marcha y de quién
export CALLEJA_WHO="<tu nombre> (<tarea>)"
```

- El robot solo se arranca con `calleja start|stop`; se compila solo con `calleja build <paquete>`. Nada de
  `ros2 launch ... robot.launch.py` ni `colcon build` a mano.
- Si `calleja busy` dice que está ocupada, no lances nada que choque: espera o pregunta a quien lo lanzó.
- No cambies la red, los usuarios ni la configuración de SSH de la Pi.

## Problemas

| Síntoma | Causa y solución |
|---|---|
| `Permission denied (publickey)` | Tu llave aún no está en la Pi (paso 3), o estás usando otra llave: `ssh -i ~/.ssh/id_ed25519 root@calleja` |
| `Could not resolve hostname calleja` | Tailscale no está activo (`sudo tailscale up`) o no ves la máquina (paso 1) |
| Se queda colgado al conectar | La Pi está apagada o sin red. Pregunta a Justo; la Pi tarda ≈ 1.5 min en volver tras encenderla |
| `WARNING: REMOTE HOST IDENTIFICATION HAS CHANGED` | La Pi se reinstaló. Avisa a Justo antes de borrar la línea de `~/.ssh/known_hosts` |
