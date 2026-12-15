# Rack 44 - rack modular de mezcla (VST3)

## Compilar en GitHub
1. Crea un repositorio nuevo en GitHub (por ejemplo "rack44").
2. Sube TODO el contenido de esta carpeta, incluida la carpeta `assets` (las imagenes)
   y `.github/workflows/build.yml`.
   Si al subir desde la web no aparece la carpeta `.github`, usa "Add file > Create new file",
   escribe `.github/workflows/build.yml` como nombre y pega el contenido.
3. Abre la pestana Actions y espera a que termine "Compilar Rack 44 (Windows)".
4. Descarga el artefacto `Rack44-VST3-Windows` y descomprimelo.
5. Copia la carpeta `Rack 44.vst3` en `C:\Program Files\Common Files\VST3`.
6. En FL Studio: Options > Manage plugins > Find installed plugins.

Si la compilacion sale en rojo, copia las lineas que digan "error" y pegalas en el chat.

## Uso
- Agregar: arrastra un modulo de la coleccion al rack (o doble clic).
- Reordenar: arrastra el modulo desde su placa con el nombre.
- Subir y bajar el rack: rueda del mouse, barra lateral o arrastrando el panel.
- Eliminar: arrastralo fuera del rack, o usa la X.
- Doble clic en una perilla: vuelve al valor inicial.
- La senal pasa de arriba hacia abajo.

## Modulos
Valvula y Cinta (saturadores), EQ Consola y EQ Seda, Comp Rayo y Comp Luz,
De-Esser, Aire y Microfono.

Microfono > Modelo: Valvula brillante, Valvula calida, Condensador estudio,
Dinamico locucion, Telefono. Son colores aproximados hechos con ecualizacion y
saturacion; no son mediciones de microfonos reales y el resultado depende del
microfono con el que se grabo.
