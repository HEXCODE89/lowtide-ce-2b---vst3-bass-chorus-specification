export type BassPatternId = 'pbass' | 'postpunk' | 'slap' | 'drone';

export interface ChorusParams {
  /** Normalized 0..1 -> Effect wet mix level */
  effectLevel: number;
  /** Normalized 0..1 -> LFO rate 0.15 Hz to 6.0 Hz (exponential taper) */
  rate: number;
  /** Normalized 0..1 -> BBD modulation sweep depth */
  depth: number;
  /** Active (true) vs buffered bypass (false) */
  engaged: boolean;
  /** LR4 crossover frequency in Hz (60..280, default 120) */
  crossoverHz: number;
  /** Stereo output wiring: stereo (A+Wet / B-Wet) vs mono sum check */
  stereoMode: 'stereo' | 'mono';
}

export interface BassPatternMeta {
  id: BassPatternId;
  label: string;
  bpm: number;
  tuning: string;
}

export const BASS_PATTERNS: BassPatternMeta[] = [
  { id: 'pbass', label: 'P-Bass Groove', bpm: 102, tuning: 'E Standard' },
  { id: 'postpunk', label: '80s Picked 8ths', bpm: 126, tuning: 'E Standard' },
  { id: 'slap', label: 'Funk Thumb & Pop', bpm: 108, tuning: 'E Standard' },
  { id: 'drone', label: '5-String Low B', bpm: 78, tuning: 'Low B0 (30.9 Hz)' },
];

export function rateNormalizedToHz(norm: number): number {
  const clamped = Math.max(0, Math.min(1, norm));
  return 0.15 * Math.pow(40, clamped); // 0.15 Hz -> 6.00 Hz
}

export function effectLevelToDb(norm: number): string {
  if (norm <= 0.005) return '-inf dB';
  const db = 20 * Math.log10(norm);
  return `${db >= 0 ? '+' : ''}${db.toFixed(1)} dB`;
}

export function depthNormalizedToMs(norm: number): number {
  const clamped = Math.max(0, Math.min(1, norm));
  return 0.35 + clamped * 4.45; // ±0.35 ms to ±4.80 ms
}

function makeAnalogWarmthCurve(): Float32Array<ArrayBuffer> {
  const samples = 2048;
  const buffer = new ArrayBuffer(samples * Float32Array.BYTES_PER_ELEMENT);
  const curve = new Float32Array(buffer);
  for (let i = 0; i < samples; i++) {
    const x = (i * 2) / samples - 1;
    // Subtle BBD compander & JFET even/odd harmonic asymmetry
    const asymmetric = x + 0.08 * x * x;
    curve[i] = Math.tanh(asymmetric * 1.45) / Math.tanh(1.45);
  }
  return curve;
}

function createRoundedTriangleWave(ctx: AudioContext): PeriodicWave {
  // Fourier series of a capacitor-rounded triangle wave (Boss CE-series LFO shape)
  const harmonics = 16;
  const real = new Float32Array(harmonics);
  const imag = new Float32Array(harmonics);
  for (let n = 1; n < harmonics; n += 2) {
    const sign = ((n - 1) / 2) % 2 === 0 ? 1 : -1;
    // Slight steeper rolloff than pure 1/n^2 rounds the triangle apex softly
    const amp = sign / Math.pow(n, 2.35);
    imag[n] = amp;
  }
  return ctx.createPeriodicWave(real, imag, { disableNormalization: false });
}

interface NoteStep {
  freq: number;
  durSteps: number;
  vel: number;
  accent?: boolean;
  pop?: boolean;
}

const PATTERN_SEQUENCES: Record<BassPatternId, NoteStep[]> = {
  pbass: [
    { freq: 41.2, durSteps: 1.8, vel: 0.95 }, // E1
    { freq: 0, durSteps: 0.2, vel: 0 },
    { freq: 41.2, durSteps: 0.9, vel: 0.72 },
    { freq: 55.0, durSteps: 0.9, vel: 0.85 }, // A1
    { freq: 61.74, durSteps: 1.6, vel: 0.92 }, // B1
    { freq: 0, durSteps: 0.4, vel: 0 },
    { freq: 73.42, durSteps: 1.0, vel: 0.86 }, // D2
    { freq: 82.41, durSteps: 1.5, vel: 0.94, accent: true }, // E2
    { freq: 73.42, durSteps: 0.8, vel: 0.78 },
    { freq: 61.74, durSteps: 1.0, vel: 0.84 },
    { freq: 55.0, durSteps: 1.5, vel: 0.88 },
    { freq: 49.0, durSteps: 1.0, vel: 0.8 }, // G1
    { freq: 41.2, durSteps: 1.8, vel: 0.92 },
    { freq: 49.0, durSteps: 0.7, vel: 0.72 },
    { freq: 55.0, durSteps: 0.9, vel: 0.82 },
    { freq: 61.74, durSteps: 0.9, vel: 0.85 },
  ],
  postpunk: [
    { freq: 82.41, durSteps: 0.85, vel: 0.9, accent: true }, // E2
    { freq: 82.41, durSteps: 0.85, vel: 0.78 },
    { freq: 98.0, durSteps: 0.85, vel: 0.86 }, // G2
    { freq: 110.0, durSteps: 0.85, vel: 0.92, accent: true }, // A2
    { freq: 123.47, durSteps: 0.85, vel: 0.88 }, // B2
    { freq: 110.0, durSteps: 0.85, vel: 0.8 },
    { freq: 98.0, durSteps: 0.85, vel: 0.84 },
    { freq: 82.41, durSteps: 0.85, vel: 0.82 },
    { freq: 65.41, durSteps: 0.85, vel: 0.92, accent: true }, // C2
    { freq: 65.41, durSteps: 0.85, vel: 0.78 },
    { freq: 73.42, durSteps: 0.85, vel: 0.85 }, // D2
    { freq: 82.41, durSteps: 0.85, vel: 0.9, accent: true }, // E2
    { freq: 98.0, durSteps: 0.85, vel: 0.86 },
    { freq: 82.41, durSteps: 0.85, vel: 0.8 },
    { freq: 73.42, durSteps: 0.85, vel: 0.84 },
    { freq: 61.74, durSteps: 0.85, vel: 0.88 }, // B1
  ],
  slap: [
    { freq: 41.2, durSteps: 0.7, vel: 1.0, accent: true },
    { freq: 0, durSteps: 0.5, vel: 0 },
    { freq: 164.81, durSteps: 0.5, vel: 0.95, pop: true }, // E3 pop
    { freq: 41.2, durSteps: 0.7, vel: 0.92 },
    { freq: 55.0, durSteps: 0.8, vel: 0.88 },
    { freq: 146.83, durSteps: 0.5, vel: 0.9, pop: true }, // D3 pop
    { freq: 61.74, durSteps: 0.7, vel: 0.9 },
    { freq: 0, durSteps: 0.5, vel: 0 },
    { freq: 49.0, durSteps: 0.75, vel: 0.96, accent: true },
    { freq: 196.0, durSteps: 0.5, vel: 0.94, pop: true }, // G3 pop
    { freq: 55.0, durSteps: 0.7, vel: 0.88 },
    { freq: 61.74, durSteps: 0.75, vel: 0.9 },
    { freq: 41.2, durSteps: 0.8, vel: 0.98, accent: true },
    { freq: 164.81, durSteps: 0.45, vel: 0.88, pop: true },
    { freq: 73.42, durSteps: 0.8, vel: 0.86 },
    { freq: 61.74, durSteps: 0.7, vel: 0.84 },
  ],
  drone: [
    { freq: 30.87, durSteps: 7.5, vel: 1.0, accent: true }, // B0
    { freq: 41.2, durSteps: 7.5, vel: 0.96 }, // E1
    { freq: 46.25, durSteps: 7.5, vel: 0.94 }, // F#1
    { freq: 61.74, durSteps: 7.5, vel: 0.96, accent: true }, // B1
  ],
};

export class BassChorusEngine {
  private ctx: AudioContext | null = null;
  private inputBus: GainNode | null = null;

  // LR4 24 dB/oct Crossover Nodes
  private lp1: BiquadFilterNode | null = null;
  private lp2: BiquadFilterNode | null = null;
  private hp1: BiquadFilterNode | null = null;
  private hp2: BiquadFilterNode | null = null;

  // Analog BBD Wet Path Nodes
  private bbdPreShaper: WaveShaperNode | null = null;
  private bbdDelay: DelayNode | null = null;
  private bbdAntiAlias: BiquadFilterNode | null = null;
  private lfoOsc: OscillatorNode | null = null;
  private lfoDepthGain: GainNode | null = null;

  // Stereo Widening & Bypass Matrix
  private wetGainL: GainNode | null = null;
  private wetGainR: GainNode | null = null;
  private masterGain: GainNode | null = null;

  // Telemetry Analysers
  private analyserL: AnalyserNode | null = null;
  private analyserR: AnalyserNode | null = null;
  private analyserMono: AnalyserNode | null = null;

  private isPlaying = false;
  private pattern: BassPatternId = 'pbass';
  private stepIndex = 0;
  private schedulerTimer: number | null = null;
  private nextNoteTime = 0;
  private currentParams: ChorusParams;

  constructor(initialParams: ChorusParams) {
    this.currentParams = { ...initialParams };
  }

  private ensureContext(): AudioContext {
    if (this.ctx) {
      if (this.ctx.state === 'suspended') {
        void this.ctx.resume();
      }
      return this.ctx;
    }

    const ctx = new AudioContext();
    this.ctx = ctx;

    this.inputBus = ctx.createGain();
    this.inputBus.gain.value = 0.85;

    // 1. Phase-coherent LR4 Crossover (cascaded 2nd-order Butterworth filters, Q = 1/sqrt(2))
    const qButterworth = Math.SQRT1_2;
    this.lp1 = ctx.createBiquadFilter();
    this.lp1.type = 'lowpass';
    this.lp1.Q.value = qButterworth;

    this.lp2 = ctx.createBiquadFilter();
    this.lp2.type = 'lowpass';
    this.lp2.Q.value = qButterworth;

    this.hp1 = ctx.createBiquadFilter();
    this.hp1.type = 'highpass';
    this.hp1.Q.value = qButterworth;

    this.hp2 = ctx.createBiquadFilter();
    this.hp2.type = 'highpass';
    this.hp2.Q.value = qButterworth;

    // Connect Input -> LR4 Split
    this.inputBus.connect(this.lp1);
    this.lp1.connect(this.lp2);

    this.inputBus.connect(this.hp1);
    this.hp1.connect(this.hp2);

    // 2. Analog MN3007 BBD Emulation Path (High band only)
    this.bbdPreShaper = ctx.createWaveShaper();
    this.bbdPreShaper.curve = makeAnalogWarmthCurve();
    this.bbdPreShaper.oversample = '2x';

    this.bbdDelay = ctx.createDelay(0.05);
    this.bbdDelay.delayTime.value = 0.0068; // 6.8 ms nominal BBD center delay

    // Clock-coupled reconstruction anti-aliasing LPF
    this.bbdAntiAlias = ctx.createBiquadFilter();
    this.bbdAntiAlias.type = 'lowpass';
    this.bbdAntiAlias.frequency.value = 4200;
    this.bbdAntiAlias.Q.value = 0.85;

    this.hp2.connect(this.bbdPreShaper);
    this.bbdPreShaper.connect(this.bbdDelay);
    this.bbdDelay.connect(this.bbdAntiAlias);

    // Rounded-triangle Boss LFO modulating BBD delay time
    this.lfoOsc = ctx.createOscillator();
    this.lfoOsc.setPeriodicWave(createRoundedTriangleWave(ctx));
    this.lfoDepthGain = ctx.createGain();
    this.lfoOsc.connect(this.lfoDepthGain);
    this.lfoDepthGain.connect(this.bbdDelay.delayTime);
    this.lfoOsc.start();

    // 3. Hardware Output Matrix (Output A = LowMono + HighDry + Wet, Output B = LowMono + HighDry - Wet)
    const drySumL = ctx.createGain();
    const drySumR = ctx.createGain();
    this.lp2.connect(drySumL);
    this.lp2.connect(drySumR);
    this.hp2.connect(drySumL);
    this.hp2.connect(drySumR);

    this.wetGainL = ctx.createGain();
    this.wetGainR = ctx.createGain();
    this.bbdAntiAlias.connect(this.wetGainL);
    this.bbdAntiAlias.connect(this.wetGainR);

    const outChannelL = ctx.createGain();
    const outChannelR = ctx.createGain();
    drySumL.connect(outChannelL);
    this.wetGainL.connect(outChannelL);

    drySumR.connect(outChannelR);
    this.wetGainR.connect(outChannelR);

    const merger = ctx.createChannelMerger(2);
    outChannelL.connect(merger, 0, 0);
    outChannelR.connect(merger, 0, 1);

    this.masterGain = ctx.createGain();
    this.masterGain.gain.value = 0.85;
    merger.connect(this.masterGain);
    this.masterGain.connect(ctx.destination);

    // Analysers for live Lissajous Phase Scope & Crossover Spectrum
    this.analyserL = ctx.createAnalyser();
    this.analyserL.fftSize = 1024;
    this.analyserL.smoothingTimeConstant = 0.78;

    this.analyserR = ctx.createAnalyser();
    this.analyserR.fftSize = 1024;
    this.analyserR.smoothingTimeConstant = 0.78;

    this.analyserMono = ctx.createAnalyser();
    this.analyserMono.fftSize = 2048;
    this.analyserMono.smoothingTimeConstant = 0.82;

    outChannelL.connect(this.analyserL);
    outChannelR.connect(this.analyserR);
    this.masterGain.connect(this.analyserMono);

    this.applyParams(this.currentParams);
    return ctx;
  }

  public updateParams(next: ChorusParams): void {
    this.currentParams = { ...next };
    if (this.ctx) {
      this.applyParams(next);
    }
  }

  private applyParams(p: ChorusParams): void {
    if (!this.ctx || !this.lp1 || !this.lp2 || !this.hp1 || !this.hp2) return;
    if (!this.lfoOsc || !this.lfoDepthGain || !this.wetGainL || !this.wetGainR || !this.bbdAntiAlias) return;

    const now = this.ctx.currentTime;
    const smooth = 0.015; // 15 ms zipper-free smoothing

    // Update LR4 crossover
    const fc = Math.max(50, Math.min(320, p.crossoverHz));
    this.lp1.frequency.setTargetAtTime(fc, now, smooth);
    this.lp2.frequency.setTargetAtTime(fc, now, smooth);
    this.hp1.frequency.setTargetAtTime(fc, now, smooth);
    this.hp2.frequency.setTargetAtTime(fc, now, smooth);

    // Update LFO rate & BBD depth
    const hz = rateNormalizedToHz(p.rate);
    this.lfoOsc.frequency.setTargetAtTime(hz, now, smooth);

    const depthSec = depthNormalizedToMs(p.depth) / 1000;
    this.lfoDepthGain.gain.setTargetAtTime(depthSec, now, smooth);

    // Subtle BBD clock anti-aliasing darkness shift with depth
    const antiAliasHz = 5100 - p.depth * 1400;
    this.bbdAntiAlias.frequency.setTargetAtTime(antiAliasHz, now, smooth);

    // Clickless JFET buffered bypass & stereo phase matrix
    const wetAmount = p.engaged ? p.effectLevel * 0.92 : 0;
    this.wetGainL.gain.setTargetAtTime(wetAmount, now, 0.012);
    // In Stereo mode: Right wet channel is inverted (-wetAmount) for authentic Boss CE stereo spread;
    // In Mono Check mode: Both channels receive +wetAmount to audition summed mono behavior.
    const rightSign = p.stereoMode === 'stereo' ? -1 : 1;
    this.wetGainR.gain.setTargetAtTime(wetAmount * rightSign, now, 0.012);
  }

  public playFootswitchClick(engaged: boolean): void {
    const ctx = this.ctx;
    if (!ctx || ctx.state !== 'running') return;
    const now = ctx.currentTime;
    const osc = ctx.createOscillator();
    const gain = ctx.createGain();
    osc.type = 'triangle';
    osc.frequency.setValueAtTime(engaged ? 210 : 165, now);
    osc.frequency.exponentialRampToValueAtTime(52, now + 0.028);

    gain.gain.setValueAtTime(0.08, now);
    gain.gain.exponentialRampToValueAtTime(0.0001, now + 0.032);

    osc.connect(gain);
    gain.connect(ctx.destination);
    osc.start(now);
    osc.stop(now + 0.035);
  }

  public setPattern(pattern: BassPatternId): void {
    this.pattern = pattern;
    this.stepIndex = 0;
  }

  public start(): void {
    const ctx = this.ensureContext();
    if (this.isPlaying) return;
    this.isPlaying = true;
    this.stepIndex = 0;
    this.nextNoteTime = ctx.currentTime + 0.04;

    const scheduleAhead = 0.14;
    const tick = () => {
      if (!this.isPlaying || !this.ctx) return;
      const meta = BASS_PATTERNS.find((m) => m.id === this.pattern) ?? BASS_PATTERNS[0];
      const stepDuration = 60 / meta.bpm / 2; // eighth-note grid
      const sequence = PATTERN_SEQUENCES[this.pattern];

      while (this.nextNoteTime < this.ctx.currentTime + scheduleAhead) {
        const note = sequence[this.stepIndex % sequence.length];
        if (note.freq > 0) {
          this.triggerBassNote(
            note.freq,
            this.nextNoteTime,
            note.durSteps * stepDuration,
            note.vel,
            Boolean(note.accent),
            Boolean(note.pop)
          );
        }
        const advanceSteps = this.pattern === 'drone' ? 8 : 1;
        this.nextNoteTime += stepDuration * advanceSteps;
        this.stepIndex = (this.stepIndex + 1) % sequence.length;
      }
      this.schedulerTimer = window.setTimeout(tick, 35);
    };
    tick();
  }

  public stop(): void {
    this.isPlaying = false;
    if (this.schedulerTimer !== null) {
      window.clearTimeout(this.schedulerTimer);
      this.schedulerTimer = null;
    }
  }

  public getIsPlaying(): boolean {
    return this.isPlaying;
  }

  private triggerBassNote(
    freq: number,
    startTime: number,
    duration: number,
    velocity: number,
    accent: boolean,
    pop: boolean
  ): void {
    if (!this.ctx || !this.inputBus) return;
    const ctx = this.ctx;

    // Layer 1: Clean sub-fundamental sine/triangle body (P-Bass warmth)
    const subOsc = ctx.createOscillator();
    subOsc.type = 'triangle';
    subOsc.frequency.setValueAtTime(freq, startTime);

    // Layer 2: Harmonic string overtone sawtooth
    const harmOsc = ctx.createOscillator();
    harmOsc.type = 'sawtooth';
    harmOsc.frequency.setValueAtTime(freq, startTime);
    harmOsc.detune.setValueAtTime(pop ? 4 : 1.5, startTime);

    const subGain = ctx.createGain();
    subGain.gain.value = pop ? 0.45 : 0.72;

    const harmGain = ctx.createGain();
    harmGain.gain.value = pop ? 0.55 : this.pattern === 'postpunk' ? 0.42 : 0.28;

    // String pluck / pick resonant low-pass filter envelope
    const bodyFilter = ctx.createBiquadFilter();
    bodyFilter.type = 'lowpass';
    bodyFilter.Q.value = pop ? 3.2 : accent ? 1.8 : 1.2;

    const peakCutoff = pop
      ? Math.min(4600, freq * 18)
      : this.pattern === 'postpunk'
        ? Math.min(2800, freq * 12)
        : Math.min(1800, freq * 9);
    const sustainCutoff = Math.max(260, freq * 3.6);

    bodyFilter.frequency.setValueAtTime(peakCutoff, startTime);
    bodyFilter.frequency.exponentialRampToValueAtTime(sustainCutoff, startTime + Math.min(0.24, duration * 0.65));

    const ampEnv = ctx.createGain();
    const peakAmp = 0.52 * velocity;
    ampEnv.gain.setValueAtTime(0.0001, startTime);
    ampEnv.gain.linearRampToValueAtTime(peakAmp, startTime + (pop ? 0.004 : 0.01));
    ampEnv.gain.exponentialRampToValueAtTime(peakAmp * 0.55, startTime + Math.min(0.18, duration * 0.5));
    ampEnv.gain.exponentialRampToValueAtTime(0.0001, startTime + duration + 0.08);

    subOsc.connect(subGain);
    harmOsc.connect(harmGain);
    subGain.connect(bodyFilter);
    harmGain.connect(bodyFilter);
    bodyFilter.connect(ampEnv);
    ampEnv.connect(this.inputBus);

    subOsc.start(startTime);
    harmOsc.start(startTime);
    subOsc.stop(startTime + duration + 0.12);
    harmOsc.stop(startTime + duration + 0.12);
  }

  public getTelemetry(
    timeL: Float32Array<ArrayBuffer>,
    timeR: Float32Array<ArrayBuffer>,
    freqBins: Uint8Array<ArrayBuffer>
  ): { active: boolean; sampleRate: number } {
    if (!this.ctx || !this.analyserL || !this.analyserR || !this.analyserMono) {
      return { active: false, sampleRate: 48000 };
    }
    this.analyserL.getFloatTimeDomainData(timeL);
    this.analyserR.getFloatTimeDomainData(timeR);
    this.analyserMono.getByteFrequencyData(freqBins);
    return { active: this.isPlaying, sampleRate: this.ctx.sampleRate };
  }

  public dispose(): void {
    this.stop();
    if (this.ctx) {
      void this.ctx.close();
      this.ctx = null;
    }
  }
}
