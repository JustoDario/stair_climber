# medir_gateo: velocidades del robot real para la autonomía

`stairclimber_vision` no tiene odometría: integra el avance y el giro con `forward_speed`, `backward_speed` y
`spin_rate_dps` (`stair_climber_manager/config/stairclimber_vision.yaml`). Son de Gazebo; en el robot real, con el
gait calibrado con los pesos, serán otras, y con ellas el rodeo del tubo (distancias y giros de 90°) sale mal.

En la Pi, con el robot en marcha normal (`calleja start`, con sensores) y nada más mandando `/cmd_vel`:

```bash
cd /root/calleja_ws/src/stair_climber/stair_climber_bringup/tools/medir_gateo
python3 medir_gateo.py avance 10     # mirando a una pared a 40-80 cm (el HC-SR04 mide el avance)
python3 medir_gateo.py atras 10      # empezando a ≈ 20 cm de la pared
python3 medir_gateo.py giro 10       # marca la orientación con cinta, mide el ángulo y:
python3 medir_gateo.py giro 10 47    # ...p. ej. 47°: imprime spin_rate_dps
```

Cada orden imprime la línea para el YAML (`forward_speed: 0.0123   # m/s, medido en el robot real`). Repetir 2-3
veces y usar la media. Manda los mismos comandos que el nodo (0.05 m/s, 0.5 rad/s) y mide 2.5 s después de parar,
como se calibró en Gazebo (el gait sigue moviéndose un poco tras la parada).
