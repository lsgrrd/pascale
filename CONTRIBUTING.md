# Cómo ayudar

## Reportar una falla

Abre un issue con:

- qué esperabas y qué pasó,
- qué PCB usas (`pcb_tht`, `pcb` o cables) y qué cafetera,
- lo que sale en `just logs`, si puedes. Borra antes el nombre de tu red y tus direcciones.

## Mandar un cambio

1. Pruébalo en el simulador con `just sim`. Casi todo lo de la pantalla se puede probar ahí.
2. Corre `just test-tactil` y `just build`. El repositorio corre lo mismo en cada pull request.
3. Si cambiaste algo de los sensores, los pines o la corriente, di si lo probaste en una báscula de verdad.
4. Si cambia la pantalla, agrega una captura.

Un cambio por pull request. Los textos de la pantalla van en español y en minúsculas.

El PCB y la caja se generan con código: edita `pcb_tht/tools/design.py` o `case_bascula/case.py` y corre `just pcb` o
`just case`. No edites a mano los archivos que salen de ahí.

Nunca subas `env.h` ni `.env`: traen las claves de tu red.

Al mandar un cambio aceptas publicarlo con la licencia de esa parte del proyecto (ver [README](README.md#licencias)).

## Fallas de seguridad

Si encuentras una, no abras un issue público: usa "Report a vulnerability" en la pestaña Security del repositorio.
