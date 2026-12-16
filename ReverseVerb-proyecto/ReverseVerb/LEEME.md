# Reverse Verb (VST3) - Guia rapida

Plugin de reverb inversa. Prod: Christian Chavez Eulogio.

## Como obtener el .vst3 (sin instalar nada)
1. Crea una cuenta gratis en https://github.com
2. Crea un repositorio nuevo (boton "New") llamado `reverse-verb`.
3. Sube TODO el contenido de esta carpeta (incluida la carpeta `.github`). En el repositorio: "uploading an existing file" y arrastra los archivos y carpetas. Pulsa "Commit changes".
4. Ve a la pestana **Actions**. Veras "Build VST3" ejecutandose (tarda 10-20 min la primera vez).
5. Cuando salga el check verde, entra a esa ejecucion y baja a **Artifacts**: descarga `ReverseVerb-VST3`.
6. Descomprime. Copia la carpeta `Reverse Verb.vst3` a `C:\Program Files\Common Files\VST3\`.

## En FL Studio
1. Options > Manage plugins > Find installed plugins (Scan).
2. Pon "Reverse Verb" en una ranura de efecto del Mixer, en la pista de tu audio.
3. Pulsa CAPTURE, reproduce el audio en FL Studio y pulsa STOP CAPTURE.
4. Toca la onda de arriba para elegir el punto. La onda de abajo es el reverse.
5. Arrastra la onda de abajo al Playlist. Si no funciona, usa ABRIR WAV y arrastra el archivo.
6. Coloca el WAV para que su final coincida con el punto elegido.
