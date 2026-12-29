<p align="center"><img src="data/icons/hicolor/128x128/apps/lynxview-logo.png" alt="LynxView" width="128"></p>

# LynxView

*Ojos de lince para tus imágenes.* — *A fast, IrfanView-style image viewer
for Linux, in C and GTK2.*

Visor de imágenes liviano, escrito en C con GTK+ 2, en la línea de
IrfanView: abre rápido, muestra **una sola imagen por ventana** y tiene a
mano lo que se usa todos los días (rotar, recortar, cambiar el tamaño,
corregir niveles) con íconos y **un atajo de teclado para cada función**.

No indexa nada ni arma miniaturas si no se las pedís: para pasar a la
imagen siguiente solo lee los nombres de los archivos. Si querés ver varias
imágenes a la vez, abrís varias ventanas. Y si querés ver la carpeta, hay
una barra lateral opcional (F9).

<p align="center"><img src="data/screenshots/lynxview.png" alt="LynxView con la barra lateral y una selección" width="720"></p>

## La familia

Ocho programas chicos y rápidos en C con GTK+ 2, con el mismo aspecto, el
mismo instalador y las mismas traducciones. Andan bien en máquinas viejas y
en Slackware 15.0 de 32 bits. Los logos son del mismo juego, en estilo
GNUstep / WindowMaker: cada animal, de perfil, con su objeto. En la barra
de tareas y en el dock, el ícono muestra lo que hace cada programa, con su
forma y su color para reconocerlo de un vistazo, y el animalito chico. La barra de herramientas
(RhinoChat no tiene, como Pidgin) se ve igual en todos: normal, con los íconos y el nombre abajo, o compacta,
solo con íconos chicos (*Ver → Barra de herramientas compacta*, *Ctrl+Alt+H*).

| Logo | Ícono | Programa | Para qué |
|---|---|---|---|
| <img src="https://raw.githubusercontent.com/asterismo/lynxview/main/data/icons/hicolor/48x48/apps/lynxview-logo.png" width="32" alt=""> | <img src="https://raw.githubusercontent.com/asterismo/lynxview/main/data/icons/hicolor/32x32/apps/lynxview.png" width="32" alt=""> | [**LynxView**](https://github.com/asterismo/lynxview) | visor de imágenes al estilo IrfanView |
| <img src="https://raw.githubusercontent.com/asterismo/rhinochat/main/data/icons/rhinochat-logo-48.png" width="32" alt=""> | <img src="https://raw.githubusercontent.com/asterismo/rhinochat/main/data/icons/rhinochat-32.png" width="32" alt=""> | [**RhinoChat**](https://github.com/asterismo/rhinochat) | mensajería XMPP (Jabber) al estilo Pidgin |
| <img src="https://raw.githubusercontent.com/asterismo/pelicanmail/main/data/icons/hicolor/48x48/apps/pelicanmail-logo.png" width="32" alt=""> | <img src="https://raw.githubusercontent.com/asterismo/pelicanmail/main/data/icons/hicolor/32x32/apps/pelicanmail.png" width="32" alt=""> | [**PelicanMail**](https://github.com/asterismo/pelicanmail) | correo al estilo Sylpheed, con OpenPGP |
| <img src="https://raw.githubusercontent.com/asterismo/otternews/main/data/icons/hicolor/48x48/apps/otternews-logo.png" width="32" alt=""> | <img src="https://raw.githubusercontent.com/asterismo/otternews/main/data/icons/hicolor/32x32/apps/otternews.png" width="32" alt=""> | [**OtterNews**](https://github.com/asterismo/otternews) | grupos de noticias (Usenet/NNTP) leídos como un foro |
| <img src="https://raw.githubusercontent.com/asterismo/crowfiler/main/data/icons/hicolor/48x48/apps/crowfiler-logo.png" width="32" alt=""> | <img src="https://raw.githubusercontent.com/asterismo/crowfiler/main/data/icons/hicolor/32x32/apps/crowfiler.png" width="32" alt=""> | [**CrowFiler**](https://github.com/asterismo/crowfiler) | archivos, a medio camino entre ROX-Filer y PCManFM |
| <img src="https://raw.githubusercontent.com/asterismo/owledit/main/data/icons/hicolor/48x48/apps/owledit-logo.png" width="32" alt=""> | <img src="https://raw.githubusercontent.com/asterismo/owledit/main/data/icons/hicolor/32x32/apps/owledit.png" width="32" alt=""> | [**OwlEdit**](https://github.com/asterismo/owledit) | editor de texto al estilo Geany, con edición en varias columnas |
| <img src="https://raw.githubusercontent.com/asterismo/dogreader/main/data/icons/hicolor/48x48/apps/dogreader-logo.png" width="32" alt=""> | <img src="https://raw.githubusercontent.com/asterismo/dogreader/main/data/icons/hicolor/32x32/apps/dogreader.png" width="32" alt=""> | [**DogReader**](https://github.com/asterismo/dogreader) | lector de PDF liviano, para leer y corregir con comentarios |
| <img src="https://raw.githubusercontent.com/asterismo/batradio/main/data/icons/hicolor/48x48/apps/batradio-logo.png" width="32" alt=""> | <img src="https://raw.githubusercontent.com/asterismo/batradio/main/data/icons/hicolor/32x32/apps/batradio.png" width="32" alt=""> | [**BatRadio**](https://github.com/asterismo/batradio) | radio por internet, al estilo Goodvibes |

Todos se compilan con `make`, se instalan con `make install` y traen
SlackBuild; los que ya tienen `./install.sh` y `./uninstall.sh` los usan
igual.

## Qué hace (versión 0.3.0)

**Ver**
- Abre JPEG, PNG, GIF (primer cuadro), BMP, TIFF, ICO, PNM, TGA, XPM y lo
  que tenga instalado gdk-pixbuf (WebP, SVG, AVIF… con sus cargadores).
- Respeta la **orientación EXIF** de las fotos de cámara y celular.
- Al abrir, la ventana toma el tamaño de la imagen (hasta el 92 % de la
  pantalla) y las imágenes grandes se ajustan sin ampliar las chicas.
- **Zoom** con la rueda (centrado en el puntero), con `+`/`-`, `1` para
  100 % y `F` o doble clic para ajustar a la ventana. Desde 200 % se ven los píxeles tal cual, sin
  suavizar: sirve para revisar el enfoque.
- La barra de estado muestra nombre y posición en la carpeta (3/120),
  tamaño, formato, peso, zoom, la selección, y **coordenadas y valor RGB
  del píxel bajo el puntero**.
- **Pantalla completa** con Enter o F11.
- Transparencias sobre damero.
- Imagen anterior y siguiente de la carpeta con **↑ y ↓** (también con
  Espacio y Retroceso, y con ← y → si la imagen entra en la ventana).
  **Re Pág y Av Pág saltan de a 10** y se detienen en la primera o la
  última. La siguiente se **precarga en un hilo**, así el salto es
  instantáneo. Con la imagen ampliada, `Ctrl+flechas` la desplazan.

**Barra lateral (F9, apagada por defecto)**
- Lista compacta con todas las imágenes de la carpeta: nombre y fecha en
  una línea (hoy muestra la hora, este año el día y el mes). Clic en una
  fila para abrirla; ↑ y ↓ recorren la lista, Re Pág y Av Pág de a 10.
- Ordenada por **las más recientes arriba**, o por nombre (`Mayús+O` o el
  desplegable de arriba). Anterior y siguiente siguen el mismo orden.
- **Miniaturas opcionales** (`T`): cada fila pasa a mostrar la miniatura
  con fecha y tamaño debajo. Se piden solo las de las filas que están a la
  vista, en un hilo aparte, así una carpeta de miles de fotos no traba nada.
  Usa el caché estándar de freedesktop (`~/.cache/thumbnails/normal`), el
  mismo de Thunar: las que ya generó Thunar aparecen al instante, y las
  que genera LynxView le sirven a él. Los JPEG se decodifican directamente
  a escala reducida, sin abrir la foto entera.
- **Retocar muchas seguidas**: con la barra a la vista, al pasar a otra
  imagen no se pregunta si guardar. La que tiene cambios queda en la lista
  **en cursiva, arriba de todo** y con un disquete a la derecha: un clic en
  el disquete la guarda sin abrirla. Si se vuelve a abrir, sigue como
  estaba, con su deshacer. **Guardar todas las modificadas**
  (`Mayús+Ctrl+A`, o el botón de los dos disquetes) las guarda de una.
  Solo al cerrar la ventana o al cambiar de carpeta se pregunta qué hacer
  con todas: guardar, descartar o cancelar. Los cambios pendientes están en
  memoria, así que conviene guardar de a tandas si son muchas fotos grandes.
- Sin la barra, LynxView no lee más que los nombres, fechas y tamaños de
  los archivos, y al cambiar de imagen pregunta si guardar, como siempre.

**Selección y recorte**
- Arrastrar con el botón izquierdo dibuja un rectángulo. Se mueve
  arrastrándolo desde adentro y se estira desde las 8 manijas o los bordes.
  Mientras se arrastra aparecen las líneas de tercios.
- Casilla **Proporción** en la barra: deja la selección libre o la fuerza
  a la proporción de la propia imagen, 1:1, 4:3, 3:4, 3:2, 2:3, 16:9, 9:16,
  5:4 o 4:5. `P` la activa o desactiva y `Mayús+P` pasa a la siguiente.
  Al cambiarla, la selección se ajusta sola.
- `Ctrl+A` selecciona todo (con proporción fija, el rectángulo más grande
  que entra, centrado). `Mayús+flechas` mueve la selección de a un píxel.
- **Recortar** (`Ctrl+Y`) y después **Guardar** (`Ctrl+S`) **sobrescribe el
  original** con un solo botón. Se escribe primero en un temporal y se
  renombra encima, así un corte de luz no deja el archivo a medias. Se
  conservan los permisos y el perfil ICC. Si preferís que pregunte antes,
  está en *Editar → Preferencias*.

**Editar**
- Rotar a la izquierda y a la derecha (`L`, `R`), voltear (`H`, `V`).
- Cambiar tamaño (`Ctrl+R`) en píxeles o porcentaje, con o sin mantener la
  proporción, y método rápido, bilineal o de alta calidad.
Todo esto está en el menú **Ajustes**:

- **Corrección automática de color** (`Mayús+U`): estira cada canal por
  separado con un 0,5 % de recorte, saca dominantes de color.
- **Niveles automáticos** (`Mayús+L`): la misma curva en los tres canales;
  mejora el contraste sin cambiar los colores.
- **Balance de blancos automático** (`Mayús+W`): supone que el promedio de
  la escena es gris ("mundo gris") y corrige solo el color, sin tocar el
  contraste.
- **Balance de blancos con un clic** (`W`): hacés clic en algo que
  debería ser blanco o gris (una pared, un papel) y toda la imagen se
  ajusta a partir de eso. Toma el promedio de 7×7 píxeles para no
  depender del ruido. Si hay una selección, usa el promedio de la
  selección.
- **Brillo y contraste** (`Mayús+C`), **gamma** (`Ctrl+Mayús+G`) y
  **saturación** (`Ctrl+Mayús+U`), cada uno con su diálogo, y los cuatro
  juntos en **brillo, contraste, gamma y saturación** (`Mayús+G`, también
  en la barra). Deslizadores con vista previa de la imagen entera.
- **Niveles (estirar)** (`Ctrl+L`): punto negro, punto blanco y gamma.
  Arranca con los valores de los niveles automáticos, para retocarlos.
- **Enfocar** (`Mayús+S` o el botón de la barra): un enfoque suave y
  típico (máscara de enfoque al 50 %, radio 0,8 px), sin diálogo; si no
  alcanza se repite, y cada vez se deshace por separado. **Enfocar con
  ajustes**
  (`Ctrl+Alt+S`): máscara de enfoque con cantidad, radio y umbral; la
  vista previa es un recorte al 100 % del centro de la selección o de lo
  que estás viendo.
- **Suavizar** (`Mayús+B`) y **suavizar con ajustes** (`Ctrl+Alt+B`):
  desenfoque gaussiano. Con radios grandes usa tres pasadas de caja, que
  tardan lo mismo para cualquier radio.
- En los diálogos, *Ver el original* compara el antes y el después.
- Escala de grises (`Ctrl+G`) y negativo (`Ctrl+Mayús+I`).
- **Deshacer y rehacer** sin límite de pasos (hasta 320 MB de memoria;
  siempre queda al menos uno).
- Copiar la imagen o la selección al portapapeles (`Ctrl+C`) y pegar una
  imagen copiada desde otro programa (`Ctrl+V`), por ejemplo una captura.
- Enviar a la papelera (`Supr`) y pasar a la siguiente.
- Guardar como (`Ctrl+Mayús+S`) en JPEG, PNG, BMP, TIFF o ICO, según la
  extensión que pongas.

**Varias ventanas**
- `lynxview a.jpg b.png c.tif` abre una ventana por imagen.
- `Ctrl+N` abre otra ventana vacía. En el diálogo *Abrir* podés marcar
  varias imágenes: la primera va a la ventana actual y el resto a ventanas
  nuevas. Lo mismo al arrastrar varios archivos.
- Si una imagen tiene cambios sin guardar, pregunta antes de cerrarla o de
  pasar a otra.

## Dependencias

**Slackware 15.0** (32 o 64 bits)

| Paquete | Serie | Para qué |
|---|---|---|
| `gtk+2`, `glib2`, `gdk-pixbuf2` | l | interfaz y lectura de imágenes |
| `gcc`, `make`, `pkg-config` | d | compilar |
| `gettext-tools` | d | traducciones (opcional) |

Todo viene en la instalación completa de Slackware 15.0. Los formatos
que gdk-pixbuf lee con cargadores aparte (WebP, AVIF…) aparecen solos si
están instalados.

**Debian / Ubuntu**

```sh
sudo apt install build-essential pkg-config gettext libgtk2.0-dev
```

Para WebP y AVIF: `webp-pixbuf-loader` y `libavif-gdk-pixbuf`.

## Instalar

La forma fácil, desde la carpeta del código:

```sh
./install.sh                  # compila e instala en /usr/local
./install.sh --deps           # además instala lo que falte (ver abajo)
./install.sh --prefix /usr    # en otro lugar
```

`install.sh` detecta el sistema y revisa las dependencias. Si falta algo,
dice qué instalar; con `--deps` lo instala solo: con `apt` en
Debian/Ubuntu; en Slackware no hace falta, ya viene todo. Pide la contraseña de root (con `sudo` o
`su`) solo para el paso de instalar.

Queda en el menú, en *Gráficos* (y en *Abrir con* para todos los tipos de imagen), con su ícono en todos
los tamaños.

**A mano, con make**

```sh
make
sudo make install             # PREFIX=/usr/local por defecto
```

**Paquete de Slackware (SlackBuild)**

```sh
./install.sh --package
```

Eso usa `slackbuild/build-all.sh`: arma el `.tgz` de
LynxView con `slackbuild/lynxview.SlackBuild` y lo instala con `upgradepkg`.
Los paquetes quedan en `/tmp`. El SlackBuild detecta solo si la máquina es
i586/i686 (32 bits) o x86_64, y también sirve suelto, al estilo
SlackBuilds.org, con `lynxview-0.3.0.tar.gz` en `slackbuild/`.

## Desinstalar

```sh
./uninstall.sh                # quita lo que instaló install.sh o el paquete
./uninstall.sh --purge        # además borra tu configuración (pregunta antes)
```

Si se instaló como paquete de Slackware, `uninstall.sh` usa `removepkg`
(también se puede correr `removepkg lynxview` directamente). Si se instaló a
mano: `sudo make uninstall`, con el mismo `PREFIX`.

`--purge` borra `~/.config/lynxview`. Las miniaturas quedan en el caché
compartido de freedesktop (`~/.cache/thumbnails`), que usan también otros
programas, así que no se tocan.

## Idiomas

| Idioma | Código |
|---|---|
| Español | `es` |
| English (idioma base del código) | `en` |
| Português (Brasil) | `pt` |
| Français | `fr` |
| Italiano | `it` |
| Deutsch | `de` |

LynxView usa el idioma del sistema (`LANG`). Para probar otro sin cambiar
nada:

```sh
LANGUAGE=fr lynxview
```

Si el idioma del sistema no está en la lista, aparece en inglés. Las
traducciones están en `po/` y se compilan con `msgfmt` (paquete
`gettext-tools` en Slackware, `gettext` en Debian/Ubuntu); sin él, el
programa se compila igual, pero solo en inglés. Las correcciones son
bienvenidas: se editan en `po/LANG.po` y se prueban con `make` y
`./lynxview`, que encuentra solo las traducciones de la carpeta `locale/`.

Para agregar un idioma:

```sh
msginit -i po/lynxview.pot -o po/nl.po -l nl_NL.UTF-8   # crear y traducir
echo nl >> po/LINGUAS
make
```

Después de cambiar textos en el código, `make pot` actualiza la plantilla
y los `.po`.

## Atajos de teclado

`F1` dentro del programa muestra la lista completa. Los principales:

| Tecla | Función | Tecla | Función |
|---|---|---|---|
| `O`, `Ctrl+O` | Abrir | `L` / `R` | Rotar izquierda / derecha |
| `Ctrl+S` | Guardar (sobrescribe) | `H` / `V` | Voltear horizontal / vertical |
| `Mayús+Ctrl+A` | Guardar todas las modificadas | | |
| `Ctrl+Mayús+S`, `S` | Guardar como | `Ctrl+Y` | Recortar a la selección |
| `↓` / `↑`, `Espacio` / `Retroceso` | Siguiente / anterior | `Ctrl+R` | Cambiar tamaño |
| `Av Pág` / `Re Pág` | 10 adelante / 10 atrás | `Ctrl+flechas` | Desplazar la imagen ampliada |
| `Inicio` / `Fin` | Primera / última | `Mayús+U` | Corrección automática de color |
| `+` / `-` | Acercar / alejar | `Mayús+L` | Niveles automáticos |
| `1` | Tamaño real | `Ctrl+G` | Escala de grises |
| `F` | Ajustar a la ventana | `Ctrl+Z` / `Ctrl+Mayús+Z` | Deshacer / rehacer |
| `Enter`, `F11` | Pantalla completa | `Ctrl+A` / `Ctrl+D` | Seleccionar todo / nada |
| `I` | Información | `P` / `Mayús+P` | Proporción fija / cambiarla |
| `Supr` | A la papelera | `Ctrl+C` / `Ctrl+V` | Copiar / pegar |
| `F5` | Recargar del disco | `Ctrl+N` | Nueva ventana |
| `Mayús+W` | Balance de blancos automático | `W` | Balance de blancos con un clic |
| `Mayús+G` | Brillo, contraste, gamma, saturación | `Mayús+S` / `Ctrl+Alt+S` | Enfocar / con ajustes |
| `Mayús+C` | Brillo y contraste | `Ctrl+L` | Niveles (estirar) |
| `Ctrl+Mayús+G` | Gamma | `Ctrl+Mayús+U` | Saturación |
| `Mayús+B` / `Ctrl+Alt+B` | Suavizar / con ajustes | `Ctrl+Mayús+I` | Negativo |
| `F9` | Barra lateral | `T` | Miniaturas en la barra |
| `Ctrl+Alt+H` | Barra de herramientas compacta | | |
| `Mayús+O` | Orden: recientes / nombre | `Ctrl+P` | Preferencias |
| `Esc` | Quitar selección, salir de pantalla completa o cerrar | `Ctrl+Q` | Salir |

Con el mouse: la rueda acerca y aleja (centrado en el puntero) y
`Mayús`+rueda desplaza a los lados; doble clic ajusta la imagen a la
ventana; arrastrar con el botón del medio o el
derecho mueve la imagen ampliada; clic derecho sin mover abre un menú con lo más usado.

## Preferencias

Las preferencias quedan en `~/.config/lynxview/lynxview.conf`: calidad JPEG
(92 por defecto), color de fondo, si se amplían las imágenes chicas, si se pregunta
antes de sobrescribir, la última proporción elegida, y la barra lateral
(si está a la vista, su ancho, miniaturas y orden).

## Formato al guardar

Guardar en JPEG vuelve a comprimir la imagen. Si no hiciste cambios,
`Ctrl+S` no hace nada, para no perder calidad de gusto. Los datos EXIF
(cámara, fecha) no se conservan al guardar; la orientación ya queda
aplicada en los píxeles. GIF, WebP, SVG y otros formatos que gdk-pixbuf
lee pero no escribe se guardan con *Guardar como*.

## Ícono

Hay dos dibujos, los dos en `data/icons/make_icons.py`, el mismo archivo en
los ocho programas de la familia, así todos siguen siendo del mismo juego
(estilo GNUstep / WindowMaker: luz arriba a la izquierda, sombra suave y
contorno fino):

- **El ícono** (`lynxview.svg` y PNG de 16 a 256 px): una galería de dos
  fotos: la de atrás inclinada, en tonos cálidos, y la de adelante con cielo
  azul, sol y lomas verdes, en grande y llenando el cuadrado, con el lince
  chico abajo a la izquierda. De 16 a 24 px va sin el animalito y con el
  contorno más grueso. Es el de la ventana, la barra de tareas, el menú y el
  dock de WindowMaker: cada programa de la familia tiene su forma y su color,
  para reconocerlo de un vistazo.
- **El logo** (`lynxview-logo.svg` y PNG de 48 a 256 px): el animal grande, de
  perfil, con su objeto. Va en *Ayuda → Acerca de* y en este README.

<p align="center"><img src="data/icons/hicolor/48x48/apps/lynxview.png" alt="ícono a 48 px" width="48" height="48"> &nbsp; <img src="data/icons/hicolor/24x24/apps/lynxview.png" alt="ícono a 24 px" width="24" height="24"> &nbsp; <img src="data/icons/hicolor/16x16/apps/lynxview.png" alt="ícono a 16 px" width="16" height="16"> &nbsp; &nbsp; &nbsp; <img src="data/icons/hicolor/64x64/apps/lynxview-logo.png" alt="logo" width="64" height="64"></p>
<p align="center"><sub>El ícono a 48, 24 y 16 px (como en la barra de tareas) y el logo.</sub></p>

Para retocarlos se edita ese archivo y se corre `make icons`.
Necesita `rsvg-convert` (librsvg, serie l de Slackware; `librsvg2-bin` en
Debian/Ubuntu). `python3 data/icons/make_icons.py --hoja logos.png` dibuja
los ocho juntos, íconos y logos.

## Plan

1. ~~Visor rápido, zoom, navegación por carpeta con precarga~~ ✔
2. ~~Selección con proporción fija, recorte, sobrescribir con un botón~~ ✔
3. ~~Rotar, voltear, tamaño, niveles automáticos, deshacer~~ ✔
4. ~~Barra lateral con la carpeta y miniaturas opcionales~~ ✔
5. Rotación JPEG sin pérdida (con libjpeg) y conservar el EXIF al guardar
6. ~~Balance de blancos, brillo, contraste, gamma, saturación, enfocar y
   suavizar con vista previa~~ ✔
7. GIF animados

## Estructura

```
data/           ícono pixel art (PNG de 16 a 256 px, SVG y el script que
                los genera), lanzador .desktop, captura de pantalla
po/             traducciones (plantilla .pot y un .po por idioma)
slackbuild/     SlackBuild y build-all.sh para el paquete .tgz
install.sh      instalador; uninstall.sh lo deshace
src/main.c      arranque, argumentos: una ventana por imagen
src/viewer.c    ventana, menús, barra de herramientas, atajos, abrir,
                guardar, deshacer, navegación por la carpeta
src/canvas.c    dibujo con zoom y caché, desplazamiento, selección
src/imgops.c    rotar, voltear, recortar, tamaño, niveles, balance de
                blancos, brillo/contraste/gamma/saturación, enfocar,
                suavizar, grises, negativo
src/fileio.c    cargar y guardar (con temporal), lista de la carpeta,
                precarga en un hilo
src/sidebar.c   barra lateral: lista de la carpeta, orden, selección
src/thumbs.c    miniaturas en un hilo, con el caché de freedesktop
src/icons.c     íconos de la barra de herramientas dibujados con cairo
src/dialogs.c   cambiar tamaño, efectos con vista previa, información,
                preferencias, atajos
src/prefs.c     preferencias
```

## Apoyá el proyecto

Este programa y los demás de la familia son software libre, hechos en
Uruguay en mis ratos libres. Si te sirven y querés ayudar a que la manada
siga creciendo, podés hacer una donación por PayPal:

<p align="center"><a href="https://www.paypal.com/donate/?hosted_button_id=79X56QG5C8SQ6"><img src="https://img.shields.io/badge/Donar_con-PayPal-00457C?style=for-the-badge" alt="Donar con PayPal"></a></p>

También ayuda mucho avisar de errores, proponer mejoras o sumar una
traducción. ¡Gracias!

## Licencia

Código: GNU GPL v3 o posterior (ver `COPYING`). Copyright © 2026 Santiago Roland Alvarez (@asterismo).
