import { useEffect, useState } from "react";
import type { Muestra } from "./tipos";

const MAX = 120;

export function useDatos() {
  const [historial, setHistorial] = useState<Muestra[]>([]);
  const [conectado, setConectado] = useState(false);

  useEffect(() => {
    const es = new EventSource("/eventos");
    es.onopen = () => setConectado(true);
    es.onerror = () => setConectado(false);
    es.onmessage = (e) => {
      const m = JSON.parse(e.data) as Muestra;
      if (!m.sis) return;
      setHistorial((h) => [...h.slice(-(MAX - 1)), m]);
    };
    return () => es.close();
  }, []);

  return { historial, actual: historial[historial.length - 1], conectado };
}
