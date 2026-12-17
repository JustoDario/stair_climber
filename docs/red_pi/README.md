# Red y acceso SSH a la Raspberry Pi

Con el robot montado no se puede enchufar el cable Ethernet a la Pi, así que la Pi se conecta sola por Wi-Fi y se
entra en ella por SSH desde el portátil, **aunque los dos estén en redes distintas**. Configurado y probado el
2026-12-16 con la Pi del robot.

| | |
|---|---|
| Placa / sistema | Raspberry Pi 3 Model B Rev 1.2 (Wi-Fi **solo 2.4 GHz**) · Ubuntu 24.04.5 Server · NetworkManager 1.46 |
| Nombre | `calleja` (antes `rpi3`) |
| Usuario | `root`, **solo con llave SSH** (sin contraseña) |
| Entrar | `ssh root@calleja` desde cualquier red, con Tailscale en el portátil |

## Cómo entrar

```bash
ssh root@calleja          # Tailscale: funciona con la Pi y el portátil en redes distintas (eduroam, taller, hotspot)
ssh root@calleja.local    # misma red, sin Tailscale (mDNS; en el taller funciona, en eduroam no se ha probado)
ssh -X root@calleja       # igual, con ventanas (GUI de calibración de los servos)
```

Para entrar desde otro portátil hacen falta dos cosas:

Guía paso a paso para la persona nueva (y su agente): [ACCESO.md](ACCESO.md).

1. **Su llave SSH en la Pi:** desde un portátil que ya entre, `ssh root@calleja 'cat >> /root/.ssh/authorized_keys' <
   su_llave.pub`.
2. **Acceso a la Pi en Tailscale.** El dueño de la cuenta la comparte desde https://login.tailscale.com/admin/machines
   (menú "⋯" → "Share"), y la otra persona instala Tailscale en su portátil
   ([instrucciones](https://tailscale.com/download/linux)). Sin Tailscale solo entra desde la misma red, con `calleja.local`
   o con la IP.

## Arquitectura

```
                       ┌────────────── Internet ──────────────┐
                       │  Tailscale (coordinación y relevo)   │
                       └───────▲──────────────────▲───────────┘
             conexiones de     │                  │   conexiones de
             salida (UDP/443)  │                  │   salida
┌──────────────────────────────┴──┐        ┌──────┴──────────────────┐
│ Pi "calleja"                    │        │ Portátil                │
│ NetworkManager, por prioridad:  │        │ cualquier red con       │
│  40 eduroam (PEAP/MSCHAPv2)     │        │ internet + Tailscale    │
│  30 Robotech (2.4 GHz)          │        │                         │
│  20 hotspot del iPhone          │        │ ssh root@calleja        │
│ calleja-netwatch (vigilante)    │        └─────────────────────────┘
└─────────────────────────────────┘
```

1. **Wi-Fi con reintentos (NetworkManager).** Tres perfiles con prioridad:
   - `eduroam` (40): toda la universidad. Es la primera desde el 2026-12-17 (decisión de Justo): es la única que hay
     junto a la escalera;
   - `robotech` (30): taller de RoboTech;
   - `hotspot` (20): hotspot del iPhone de Justo.

   Al arrancar, o al perder la red, se conecta a la de más prioridad que vea. `autoconnect-retries 0` = reintenta
   para siempre. El ahorro de energía del Wi-Fi está desactivado, porque en la Pi provoca cortes y latencia en SSH.
   Si ya está conectada a una red, NetworkManager normalmente no se cambia solo a otra de más prioridad que aparezca
   después (comportamiento conocido, no probado aquí). Para cambiarla a mano: `nmcli con up hotspot`.
2. **Tailscale** (cuenta de Justo, nodo `calleja`, 100.78.83.15). La Pi y el portátil solo abren conexiones de
   salida, así que funciona aunque la red aísle a los equipos o no deje entrar conexiones. Si la red bloquea UDP,
   Tailscale pasa por HTTPS (443) a través de un servidor de relevo.
3. **mDNS (avahi):** `calleja.local` en la misma red.
4. **Vigilante `calleja-netwatch`** (servicio de systemd, script [`calleja-netwatch.sh`](calleja-netwatch.sh)). Cada
   10 s comprueba el Wi-Fi:
   - si `wlan0` deja de estar disponible durante 60 s, recarga el driver `brcmfmac`;
   - si está conectado pero no llega ni al gateway ni a internet durante 120 s, pasa a la siguiente red conocida
     visible (si no hay otra, apaga y enciende la radio);
   - si lleva 60 s sin red (desconectado o atascado "conectando"), activa a mano las redes conocidas visibles **por
     turnos**, de más a menos prioridad, cada 60 s (cada intento espera hasta 90 s). Así eduroam, que tiene la
     prioridad más alta, no bloquea las demás cuando se ve pero no se puede asociar (2026-12-17, ver abajo). Además,
     cuando el 802.1X de eduroam caduca, NetworkManager lo trata como "no-secrets" y bloquea su autoconexión hasta
     que alguien lo active a mano, aunque `autoconnect-retries` sea 0 (infinito).

   Log: `journalctl -u calleja-netwatch`.
5. **Red de rescate `Calleja-AP` (desactivada):** ver "Limitaciones".

### Por qué no basta con la red de la universidad

- **La Pi 3B solo tiene Wi-Fi de 2.4 GHz:** no ve `Robotech_5G` (canal 149, 5 GHz). El router del taller también emite
  `Robotech` en 2.4 GHz con la misma clave, y esa es la que usa.
- **eduroam** es WPA2-Enterprise y, en general, no deja que un equipo abra conexiones hacia otro. Por eso el acceso
  principal es Tailscale, que solo necesita salida a internet.

## Ensayos (2026-12-16, robot montado, servos sin conectar)

| Prueba | Resultado |
|---|---|
| Pi solo en eduroam, portátil en `Robotech_5G` | `ssh root@calleja` funciona. Tailscale conecta directo por UDP (21 ms), sin relevo |
| Reinicio de la Pi sin cable | Vuelve sola a `Robotech` (la de más prioridad). Accesible por `ssh root@calleja` a los **96 s** del reinicio, todos los servicios activos |
| `ssh root@calleja.local` en el taller (portátil en `Robotech_5G`, Pi en `Robotech`) | Funciona |
| eduroam con la contraseña guardada como hash NT | **Falla**: NetworkManager la manda como texto y el servidor la rechaza (2 intentos). Se guarda en claro (ver "Seguridad") |
| eduroam con la contraseña en claro | Funciona (servidor `europa.urjc.es`, certificado verificado), con salida a internet |
| eduroam junto a la escalera del Lab III (2026-12-16, 20:01) | **Falla**: se asocia (señal 37 %) y empieza PEAP, pero el TLS no avanza en 25 s, con avisos de subtensión en la Pi. 3 intentos y NetworkManager deja el perfil bloqueado ("no-secrets"): la Pi se queda sin red hasta que aparece el hotspot |
| eduroam con `auth-timeout` 90 s y el vigilante nuevo (2026-12-17, otra ubicación) | Funciona: de hotspot a eduroam en 7 s, EAP en < 1 s, ping a internet 25 ms, `ssh root@calleja` por Tailscale |
| eduroam desde el pasillo del Lab III, con el robot montado (2026-12-17, 18:51) | **Falla**: al perder `Robotech`, eduroam no llega ni a asociarse ("association took too long" dos veces en 3 min, avisos de subtensión). A las 18:54 se pasa al hotspot del iPhone: tiene internet, pero Tailscale por datos móviles y relevo se corta y `ssh root@calleja` no entra. Hubo que reiniciar la Pi en `Robotech`. Cambios: eduroam a prioridad 40 y vigilante que rota entre redes |
| Red de rescate `Calleja-AP` | **Falla**: la Pi crea la red, pero el portátil no consigue asociarse |
| Hotspot del iPhone ("Maximizar compatibilidad"), portátil en `Robotech_5G` | `ssh root@calleja` funciona. La Pi sale por los datos móviles; Tailscale pasa por el servidor de relevo (Madrid), sin conexión directa |

## Seguridad

- SSH solo con llave (`PasswordAuthentication no`, `PermitRootLogin prohibit-password`). Llaves autorizadas: las de
  Justo y Erik.
- **eduroam usa las credenciales personales de un miembro del equipo.** La contraseña está en claro en
  `/etc/netplan/90-NM-*.yaml` (permisos 600, solo root): cualquiera con root en la Pi puede leerla. NetworkManager no
  acepta el formato hash. Si cambia esa contraseña, hay que actualizarla en la Pi (ver "Mantenimiento").
- El perfil de eduroam solo acepta servidores con certificado de `*.urjc.es` firmado por la CA de eduroam
  (`/etc/NetworkManager/eduroam-ca.pem`, del [instalador oficial](https://cat.eduroam.org)). Así otra red llamada
  "eduroam" no puede quedarse con la contraseña.
- Las claves **no** están en el repo: [`secrets.env.example`](secrets.env.example) dice qué hace falta.
- La clave de Tailscale del nodo caduca el 2027-06-14 si no se desactiva la caducidad (panel de Tailscale → `calleja`
  → "Disable key expiry").

## Mantenimiento

```bash
ssh root@calleja
nmcli -t -f DEVICE,STATE,CONNECTION dev                  # a qué red está conectada
nmcli -f IN-USE,SSID,CHAN,SIGNAL dev wifi list           # redes que ve
nmcli con up hotspot                                     # cambiar de red a mano
nmcli con modify robotech wifi-sec.psk '<nueva>'         # cambiar una clave
nmcli con add type wifi ifname wlan0 con-name casa ssid '<SSID>' wifi-sec.key-mgmt wpa-psk \
  wifi-sec.psk '<clave>' connection.autoconnect-priority 25 connection.autoconnect-retries 0   # red nueva
tailscale status                                         # estado de Tailscale
journalctl -u calleja-netwatch -u NetworkManager -b      # qué ha pasado desde el arranque
```

- **Nueva contraseña de eduroam:** desde el portátil, si ya tiene eduroam guardado, sin que se vea:
  `nmcli -s -g 802-1x.password con show eduroam | ssh root@calleja /root/red_pi/setup_red_pi.sh edu-plain`.
- **Ojo con las redes de 5 GHz:** la Pi 3B no las ve. Del hotspot del iPhone: activar "Maximizar compatibilidad".
- **Si nada funciona:** con la Pi fuera del robot, cable Ethernet al portátil con "Compartida con otros equipos"
  (en NetworkManager: `ipv4.method shared`). La Pi coge IP por DHCP (`nmap -sn 10.42.0.0/24`).

## Cómo se configuró (para repetirlo en otra Pi)

[`setup_red_pi.sh`](setup_red_pi.sh), como root en la Pi, con `secrets.env`, `eduroam-ca.pem` y `calleja-netwatch.sh`
en la misma carpeta:

1. `./setup_red_pi.sh check`: estado actual.
2. `./setup_red_pi.sh install`:
   - instala `network-manager`, `avahi-daemon`, `iw` y Tailscale;
   - crea los perfiles Wi-Fi y el vigilante;
   - configura SSH;
   - cambia el nombre a `calleja`;
   - impide que cloud-init vuelva a poner `rpi3` al arrancar.
3. `systemd-run --unit calleja-switch ./setup_red_pi.sh switch`: pasa netplan de `systemd-networkd` a NetworkManager.
   Corta la sesión SSH por cable: hay que volver a buscar la IP. `./setup_red_pi.sh rollback` lo deshace.
4. `tailscale up --hostname=calleja --accept-dns=false`, abrir la URL que imprime y aprobar el equipo.

La primera vez la Pi tuvo internet por el cable compartido desde el portátil. Este procedimiento sustituye a la guía
anterior de un solo Wi-Fi con netplan: ahora netplan solo dice "usa NetworkManager"
(`/etc/netplan/01-network-manager-all.yaml`). La configuración original está en `/root/netplan-backup`.

## Limitaciones y trabajo pendiente

- **Red de rescate `Calleja-AP`:** sería la red propia de la Pi para entrar sin ninguna red. Está desactivada
  (`NOCONN_AP_S=0` en el vigilante). Con NetworkManager y el driver `brcmfmac` de la Pi 3B:
  - sin `pmf disable`, la red no llega a crearse ("Hotspot network creation took too long");
  - con `pmf disable`, se crea, pero el portátil se desasocia al instante (motivo 17) y la Pi registra errores
    `brcmf_vif_set_mgmt_ie: vndr ie set error : -52`.

  Hipótesis sin comprobar: hostapd en lugar del modo AP de wpa_supplicant, u otro firmware. Mientras no funcione, el
  vigilante no la levanta, porque mientras tanto la Pi no buscaría las redes conocidas.
- Sin probar: eduroam en otros edificios (el aislamiento entre equipos puede cambiar, pero
  Tailscale no depende de eso).
- ROS 2 entre el portátil y la Pi (RViz, teleop): el descubrimiento de DDS no pasa por Tailscale (no hay multicast).
  Si hace falta, configurar `ROS_STATIC_PEERS` o un discovery server. Lanzar por SSH no lo necesita.
