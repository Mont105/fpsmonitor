import type { ReactNode } from "react";
import { Area, AreaChart, ResponsiveContainer, YAxis } from "recharts";

export const VERDE = "#8be9a0";
export const NARANJA = "#ffb86c";
export const ROJO = "#ff5555";
export const GRIS = "#888888";

export function colorTemp(v: number | null | undefined, aviso: number, peligro: number) {
  if (v == null) return GRIS;
  return v >= peligro ? ROJO : v >= aviso ? NARANJA : VERDE;
}

export function colorFps(v: number | null | undefined) {
  if (v == null) return GRIS;
  return v < 30 ? ROJO : v < 55 ? NARANJA : VERDE;
}

export const num = (v: number | null | undefined, d = 0) => (v == null ? "--" : v.toFixed(d));

interface Props {
  titulo: string;
  valor: string;
  unidad?: string;
  color: string;
  serie: { v: number | null }[];
  max?: number;
  children?: ReactNode;
}

export default function Tarjeta({ titulo, valor, unidad, color, serie, max, children }: Props) {
  return (
    <section className="tarjeta">
      <header>{titulo}</header>
      <div className="valor" style={{ color }}>
        {valor}
        {unidad && <small>{unidad}</small>}
      </div>
      <div className="grafico">
        <ResponsiveContainer width="100%" height="100%">
          <AreaChart data={serie} margin={{ top: 2, right: 0, bottom: 0, left: 0 }}>
            <YAxis hide domain={[0, max ?? "auto"]} />
            <Area type="monotone" dataKey="v" stroke={color} fill={color} fillOpacity={0.18} strokeWidth={1.5} isAnimationActive={false} connectNulls />
          </AreaChart>
        </ResponsiveContainer>
      </div>
      {children && <footer>{children}</footer>}
    </section>
  );
}
