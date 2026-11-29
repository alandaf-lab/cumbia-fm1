// Los casetes de pocketcumbia. Dos estantes: "cumbias" y "rebajadas"; cada estante, sus volúmenes en orden.
// El último volumen de cada estante con abierto: true es "Lo nuevo" (ahí entran las canciones que vas aprobando).
// Cada volumen: hasta 12 canciones (las primeras 6 son el lado A, las otras el lado B).
// Canción: id corto sin espacios (va en la liga para compartir) · daw: true si la terminaron en su DAW
window.CASETES = [
  { estante: "cumbias", vol: 1, canciones: [
    { id: "prueba-1", titulo: "Prueba uno", artista: "Alan Daf", ciudad: "Monterrey", ig: "", audio: "audio/a.mp3" },
    { id: "prueba-3", titulo: "Prueba tres, boom bap", artista: "Alan Daf", ciudad: "Monterrey", ig: "", audio: "audio/c.mp3", daw: true },
  ] },
  { estante: "cumbias", vol: 2, abierto: true, canciones: [
    { id: "prueba-6", titulo: "Prueba seis", artista: "Alan Daf", ciudad: "Monterrey", ig: "", audio: "audio/f.mp3" },
  ] },
  { estante: "rebajadas", vol: 1, canciones: [
    { id: "prueba-2", titulo: "Prueba dos, rebajada", artista: "Alan Daf", ciudad: "Monterrey", ig: "", audio: "audio/b.mp3" },
    { id: "prueba-4", titulo: "Prueba cuatro, bien rebajada", artista: "Alan Daf", ciudad: "Monterrey", ig: "", audio: "audio/d.mp3" },
  ] },
  { estante: "rebajadas", vol: 2, abierto: true, canciones: [
    { id: "prueba-5", titulo: "Prueba cinco", artista: "Alan Daf", ciudad: "Monterrey", ig: "", audio: "audio/e.mp3" },
  ] },
];
