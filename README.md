# PlayTrace

Versión modificada para Switch 2 de [NX Activity Log](https://github.com/tallbl0nde/NX-Activity-Log) (tallbl0nde), que mide el tiempo de los juegos
iniciados con [nx2-flow](https://github.com/Olmectron/nx2-flow) y [NUPlay](https://github.com/amariscalc/NUPlay), además de los nativos.

> No es una versión oficial: los fallos de esta no son cosa de tallbl0nde. Se ha usado en una Switch 2, pero la exactitud de los tiempos no se ha contrastado.

![Resumen](Images/resumen.png)

| Juegos | Tu año |
| --- | --- |
| ![Juegos](Images/juegos.png) | ![Tu año](Images/tu-ano.png) |

(Capturas de un simulador en PC, con juegos inventados.)

## Instalar

1. Copia `PlayTrace.nro` en la carpeta `switch` de la SD y ábrelo desde hbmenu. No hay que reiniciar.
2. Juega con nx2-flow o NUPlay y vuelve a abrir la app: ábrela de vez en cuando, porque nx2-flow solo recuerda las dos últimas veces de cada juego.

Los datos siguen en `/switch/NX-Activity-Log/` y `/config/NX-Activity-Log/`, las carpetas de la app original, para no perder el historial. Si tenías `NX-Activity-Log.nro`, bórralo.

Para quitarlo, borra el `.nro`, `/switch/NX-Activity-Log/` y `/kaihen/plugins/nx-activity-tracker/`.

## Pantallas

**L** y **R** cambian de sección, y **ZL** y **ZR** de fecha.

- **Resumen:** esta semana comparada con la anterior hasta la misma hora, días seguidos jugando, último juego y lo más jugado del mes.
- **Tu año** (**X** en Resumen): tiempo por mes, días jugados, racha, partida más larga y lo más jugado de cada año.
- **Actividad:** gráfica y juegos de un día, mes o año.
- **Juegos:** todos, con su consola y lanzador. **Y** filtra por consola y muestra el tiempo de cada una; **X** los ordena.
- **Ficha de un juego:** con **−** se corrige su nombre, o su carátula por una de `/switch/NX-Activity-Log/covers/` (`.jpg` o `.png`, 2 MB como mucho).
- **Ajustes:** entre otros, qué sección se abre al empezar, los colores y la copia de seguridad.

## Copia de seguridad

**Ajustes → Guardar copia** deja en `/switch/NX-Activity-Log/backups/` el historial entero (también lo que solo está en el registro de la consola), los ajustes y los nombres y carátulas corregidos. Pásala a un PC.

**Recuperar copia** añade las partidas de las horas en las que no hay nada apuntado, sin repetir las demás, y sustituye los ajustes. En otra consola, cada partida va al usuario con el mismo nombre.

## Cómo funciona

La consola apunta todo el tiempo al juego sobre el que abriste hbmenu. Al abrirse, la app cruza ese registro con las horas de inicio
que dejan los lanzadores: `run.log` y `recent.txt` de NUPlay, y los registros de cada juego de nx2-flow. Así recupera también partidas de antes de instalarla.

Además lleva dentro un plugin de kaiHEN, que instala sola. Mira cada 10 segundos qué juego corre, y es más preciso. Con un kaiHEN del 8 de
diciembre de 2026 o posterior se activa al abrir la app. Con uno anterior, en el siguiente arranque de la consola. No es necesario.

Con el plugin:

| Se mide | Cómo se reconoce |
| --- | --- |
| nx2-flow y NUPlay, cargador de juegos | `<carpeta del juego>/running` |
| nx2-flow y NUPlay (Switch 1), LayeredFS | `/nx2-flow/.layered` |
| Emuladores de NUPlay | `recent.txt`, `back-to.txt` y el `log.txt` del emulador |
| Juegos nativos | El registro de la consola |

## Límites

- Sin el plugin, si sales de un juego al menú de su lanzador, ese rato cuenta hasta que abras otro juego o esta app, o cierres el título.
- Los juegos de los plugins de nx2-flow (Dolphin, Toronja) no se miden: nx2-flow no deja escrito cuál se abrió.
- Con Dreamcast en NUPlay, RetroArch vuelve a hbmenu, y ese rato cuenta hasta que abras NUPlay o cierres la aplicación.
- Tras un juego por LayeredFS, abrir hbmenu sobre el mismo título cuenta como juego hasta que abras nx2-flow o NUPlay.
- Si se va la luz, se pierde un minuto como mucho.
- Se han quitado las actualizaciones automáticas (bajarían la versión de Switch 1) y el reemplazo de la página de usuario.

## Si algo falla

En `/switch/NX-Activity-Log/`:

- `games/`: nombre e imagen de los juegos que la app ha tenido que leer de su propio archivo. Se puede borrar.
- `app.log`: qué encontró la app la última vez que se abrió.
- `plugin.log`: qué servicios de la consola pudo abrir el plugin. Si no existe, el plugin no arrancó: mira `/kaihen/plugin-status.txt`.
- `sessions.tsv`: las sesiones medidas, una línea por tramo.
- `restored.tsv`: las partidas recuperadas de una copia. Si se borra, dejan de contar.
- `custom/`: los nombres y carátulas corregidos.
- `ignore-focus`: crea este archivo vacío si el tiempo sale a cero o muy corto. El menú HOME dejará de pausar la cuenta.

## Compilar

Con [ounce-devkit](https://github.com/ouncebrew/ounce-devkit): `make`. Las pruebas, en un PC con gcc: `make test`.

## Créditos y licencias

- PlayTrace: [fabiiogonzalez8](https://github.com/fabiiogonzalez8), 2026.
- [NX Activity Log](https://github.com/tallbl0nde/NX-Activity-Log), de tallbl0nde: la base de esta app. Licencia MIT (`LICENSE`), también para lo añadido.
- [nx2-flow](https://github.com/Olmectron/nx2-flow), de Olmectron, y [NUPlay](https://github.com/amariscalc/NUPlay), de amariscalc y Riky_Xerez: los lanzadores cuyos archivos lee. No se incluye su código.
- Las librerías y sus licencias, en `Application/romfs/licenses.txt`. Van dentro del `.nro`, y la app deja una copia en `/switch/NX-Activity-Log/licenses.txt`.
