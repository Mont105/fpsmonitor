import Tarjeta, { GRIS, VERDE, colorFps, colorTemp, num } from "./Tarjeta";
import { useDatos } from "./useDatos";

export default function App() {
  const { historial, actual, conectado } = useDatos();
  const s = actual?.sis;
  const fp = actual?.fps;
  const vivo = !!fp?.vivo;
  const gpu = s != null && s.gpu_temp !== undefined;

  const serie = (f: (m: (typeof historial)[number]) => number | null | undefined) =>
    historial.map((m) => ({ v: f(m) ?? null }));

  return (
    <main>
      <h1>
        mont-fps
        <span className={conectado ? "estado ok" : "estado"}>{conectado ? "en vivo" : "sin conexión"}</span>
        {vivo && <span className="proceso">{fp?.proceso}</span>}
      </h1>

      {!s ? (
        <p className="vacio">Esperando datos del servidor…</p>
      ) : (
        <div className="rejilla">
          <Tarjeta
            titulo="FPS"
            valor={vivo ? num(fp?.fps) : "--"}
            color={vivo ? colorFps(fp?.fps) : GRIS}
            serie={serie((m) => (m.fps?.vivo ? m.fps.fps : null))}
          >
            {vivo ? (
              <>
                1% low {num(fp?.low1)} · 0.1% low {num(fp?.low01)} · {num(fp?.ms, 1)} ms
              </>
            ) : (
              "sin juego activo"
            )}
          </Tarjeta>

          <Tarjeta titulo="CPU" valor={num(s.cpu_uso)} unidad="%" color={VERDE} max={100} serie={serie((m) => m.sis.cpu_uso)}>
            <span style={{ color: colorTemp(s.cpu_temp, 70, 85) }}>{num(s.cpu_temp)} °C</span> · {num(s.cpu_mhz_prom)}/
            {num(s.cpu_mhz_max)} MHz · núcleo máx {num(s.cpu_nucleo_max)}%
          </Tarjeta>

          {gpu && (
            <Tarjeta titulo="GPU" valor={num(s.gpu_uso)} unidad="%" color={VERDE} max={100} serie={serie((m) => m.sis.gpu_uso)}>
              <span style={{ color: colorTemp(s.gpu_temp, 75, 90) }}>{num(s.gpu_temp)} °C</span> · {num(s.gpu_sclk)}/
              {num(s.gpu_mclk)} MHz · {num(s.gpu_w)} W
            </Tarjeta>
          )}

          {gpu && (
            <Tarjeta
              titulo="VRAM"
              valor={num(s.vram_usada, 1)}
              unidad={` / ${num(s.vram_total, 1)} GB`}
              color={VERDE}
              max={s.vram_total ?? undefined}
              serie={serie((m) => m.sis.vram_usada)}
            />
          )}

          <Tarjeta
            titulo="RAM"
            valor={num(s.ram_usada, 1)}
            unidad={` / ${num(s.ram_total, 1)} GB`}
            color={VERDE}
            max={s.ram_total}
            serie={serie((m) => m.sis.ram_usada)}
          >
            {num(s.ram_libre, 1)} GB libres
          </Tarjeta>
        </div>
      )}
    </main>
  );
}
