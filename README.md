# Seguidor solar IoT · Grupo 3

Prototipo académico de un seguidor de un eje y un panel de referencia. El ESP32 mueve el servo según cuatro LDR. Dos potenciómetros representan la potencia de ambos paneles en Wokwi. Las lecturas son sintéticas.

## Ejecutar el nodo

1. Abrir [el proyecto de Wokwi](https://wokwi.com/projects/481862573784091649) y pulsar **Start the simulation**.
2. Esperar el mensaje «MQTT online». Cambiar los valores de los potenciómetros y la iluminación de las LDR para observar potencia y ángulo.
3. Para reproducir el circuito en un proyecto nuevo de ESP32 DevKitC V4, copiar `sketch.ino`, `diagram.json` y `libraries.txt`. Wokwi utiliza las bibliotecas MQTT de 256dpi y ESP32Servo.

## Observar el Last Will desde Ubuntu

El broker público se usa exclusivamente con datos sintéticos. Dos ejecuciones simultáneas con la misma raíz pueden mezclarse. Para una sesión independiente, crear una copia del proyecto y cambiar el sufijo en la raíz de ambos temas y en el suscriptor.

```bash
mosquitto_sub -h test.mosquitto.org -p 1883 -q 1 \
  -t 'uide/g3/guaman/solar/s5-7f29/seguidor/+' -F '%I %t %q %r %p'
```

Mantener el suscriptor abierto, arrancar la simulación y registrar la hora en que aparece `online`. Confirmar que llegan lecturas al tema `telemetria`. Anotar la hora y pulsar **Stop** en Wokwi. El broker debe publicar `offline` en el tema `estado` al detectar la desconexión. La meta es observarlo en menos de 30 s. Reiniciar y comprobar que llega un nuevo `online`.

| Mensaje | QoS | Retención |
|---|---:|---|
| JSON de telemetría | 1 | No |
| `online` y Last Will `offline` | 1 | Sí |

La cola en RAM guarda hasta 24 lecturas. En caso de saturación se descarta la más antigua y aumenta el contador `perdidas_locales`. En la Fase II, el servidor deduplicará por `node_id`, `boot_id` y `seq`. Los datos reales se enviarán a un broker propio con TLS y control de acceso por tema.
