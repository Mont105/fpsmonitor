export interface Fps {
  vivo: boolean;
  proceso: string;
  fps?: number;
  low1?: number | null;
  low01?: number | null;
  ms?: number;
}

export interface Sis {
  cpu_uso: number | null;
  cpu_nucleo_max: number | null;
  cpu_temp: number | null;
  cpu_mhz_prom: number | null;
  cpu_mhz_max: number | null;
  ram_usada: number;
  ram_libre: number;
  ram_total: number;
  gpu_temp?: number | null;
  gpu_sclk?: number | null;
  gpu_mclk?: number | null;
  gpu_w?: number | null;
  gpu_uso?: number | null;
  vram_usada?: number | null;
  vram_total?: number | null;
}

export interface Muestra {
  t: number;
  fps: Fps | null;
  sis: Sis;
}
