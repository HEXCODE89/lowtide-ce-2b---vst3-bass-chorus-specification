import React, { useCallback, useEffect, useRef, useState } from 'react';
import {
  ChorusParams,
  depthNormalizedToMs,
  effectLevelToDb,
  rateNormalizedToHz,
} from '../audio/bassChorusEngine';

interface StompboxPedalProps {
  params: ChorusParams;
  onChange: (patch: Partial<ChorusParams>) => void;
  onToggleBypass: () => void;
}

interface KnobConfig {
  id: 'effectLevel' | 'rate' | 'depth';
  label: string;
  cx: number;
  cy: number;
  defaultValue: number;
  formatValue: (v: number) => string;
}

const KNOB_CONFIGS: KnobConfig[] = [
  {
    id: 'effectLevel',
    label: 'E. LEVEL',
    cx: 86,
    cy: 112,
    defaultValue: 0.62,
    formatValue: (v) => `${Math.round(v * 100)}% (${effectLevelToDb(v)})`,
  },
  {
    id: 'rate',
    label: 'RATE',
    cx: 190,
    cy: 112,
    defaultValue: 0.49,
    formatValue: (v) => `${rateNormalizedToHz(v).toFixed(2)} Hz`,
  },
  {
    id: 'depth',
    label: 'DEPTH',
    cx: 294,
    cy: 112,
    defaultValue: 0.58,
    formatValue: (v) => `${Math.round(v * 100)}% (±${depthNormalizedToMs(v).toFixed(2)} ms)`,
  },
];

const FLUTE_ANGLES = Array.from({ length: 24 }, (_, i) => (i * 360) / 24);
const TICK_ANGLES = Array.from({ length: 11 }, (_, i) => -135 + i * 27);

function clamp01(v: number): number {
  return Math.max(0, Math.min(1, v));
}

export const StompboxPedal: React.FC<StompboxPedalProps> = ({
  params,
  onChange,
  onToggleBypass,
}) => {
  const [activeKnob, setActiveKnob] = useState<KnobConfig['id'] | null>(null);
  const [hoveredKnob, setHoveredKnob] = useState<KnobConfig['id'] | null>(null);
  const [pedalPressed, setPedalPressed] = useState(false);
  const [ledBreath, setLedBreath] = useState(1);

  const dragStateRef = useRef<{
    id: KnobConfig['id'];
    startY: number;
    startValue: number;
  } | null>(null);

  // Subtle LFO rail breathing on the active red CHECK LED
  useEffect(() => {
    if (!params.engaged) {
      setLedBreath(0);
      return;
    }
    let rafId = 0;
    const startTime = performance.now();
    const animate = (now: number) => {
      const hz = rateNormalizedToHz(params.rate);
      const elapsed = (now - startTime) / 1000;
      const wave = 0.88 + 0.12 * Math.sin(elapsed * hz * Math.PI * 2);
      setLedBreath(wave);
      rafId = requestAnimationFrame(animate);
    };
    rafId = requestAnimationFrame(animate);
    return () => cancelAnimationFrame(rafId);
  }, [params.engaged, params.rate]);

  const handleKnobPointerDown = useCallback(
    (e: React.PointerEvent<SVGGElement>, knob: KnobConfig) => {
      e.preventDefault();
      e.stopPropagation();
      e.currentTarget.setPointerCapture(e.pointerId);
      setActiveKnob(knob.id);
      dragStateRef.current = {
        id: knob.id,
        startY: e.clientY,
        startValue: params[knob.id],
      };
    },
    [params]
  );

  const handleKnobPointerMove = useCallback(
    (e: React.PointerEvent<SVGGElement>) => {
      const drag = dragStateRef.current;
      if (!drag) return;
      const deltaY = drag.startY - e.clientY;
      const sensitivity = e.shiftKey ? 1200 : 200;
      const next = clamp01(drag.startValue + deltaY / sensitivity);
      onChange({ [drag.id]: next });
    },
    [onChange]
  );

  const handleKnobPointerUp = useCallback((e: React.PointerEvent<SVGGElement>) => {
    if (dragStateRef.current) {
      if (e.currentTarget.hasPointerCapture(e.pointerId)) {
        e.currentTarget.releasePointerCapture(e.pointerId);
      }
      dragStateRef.current = null;
      setActiveKnob(null);
    }
  }, []);

  const handleKnobWheel = useCallback(
    (e: React.WheelEvent<SVGGElement>, knob: KnobConfig) => {
      e.preventDefault();
      const step = e.shiftKey ? 0.005 : 0.025;
      const dir = e.deltaY < 0 ? 1 : -1;
      onChange({ [knob.id]: clamp01(params[knob.id] + dir * step) });
    },
    [onChange, params]
  );

  const handleKnobKeyDown = useCallback(
    (e: React.KeyboardEvent<SVGGElement>, knob: KnobConfig) => {
      const step = e.shiftKey ? 0.01 : 0.05;
      if (e.key === 'ArrowUp' || e.key === 'ArrowRight') {
        e.preventDefault();
        onChange({ [knob.id]: clamp01(params[knob.id] + step) });
      } else if (e.key === 'ArrowDown' || e.key === 'ArrowLeft') {
        e.preventDefault();
        onChange({ [knob.id]: clamp01(params[knob.id] - step) });
      } else if (e.key === 'Home') {
        e.preventDefault();
        onChange({ [knob.id]: 0 });
      } else if (e.key === 'End') {
        e.preventDefault();
        onChange({ [knob.id]: 1 });
      } else if (e.key === '0' || e.key === 'r' || e.key === 'R') {
        e.preventDefault();
        onChange({ [knob.id]: knob.defaultValue });
      }
    },
    [onChange, params]
  );

  return (
    <div className="relative flex items-center justify-center select-none">
      {/* Photorealistic Boss CE-2B Stompbox SVG */}
      <svg
        viewBox="0 0 380 618"
        className="w-auto h-[84vh] max-h-[740px] max-w-[92vw] drop-shadow-[0_28px_44px_rgba(0,0,0,0.82)]"
        role="group"
        aria-label="LowTide CE-2B Bass Chorus Stompbox Interface"
      >
        <defs>
          {/* Die-cast anodized metallic bronze-brown enclosure gradients */}
          <linearGradient id="chassisBody" x1="0%" y1="0%" x2="100%" y2="100%">
            <stop offset="0%" stopColor="#846046" />
            <stop offset="22%" stopColor="#6B4C36" />
            <stop offset="65%" stopColor="#523826" />
            <stop offset="100%" stopColor="#352317" />
          </linearGradient>

          <linearGradient id="chassisHighlightRim" x1="0%" y1="0%" x2="0%" y2="100%">
            <stop offset="0%" stopColor="#B89071" stopOpacity="0.85" />
            <stop offset="15%" stopColor="#7A583F" stopOpacity="0.4" />
            <stop offset="85%" stopColor="#281A10" stopOpacity="0.8" />
            <stop offset="100%" stopColor="#1A110B" stopOpacity="0.95" />
          </linearGradient>

          <linearGradient id="knobDeckRecess" x1="0%" y1="0%" x2="0%" y2="100%">
            <stop offset="0%" stopColor="#3A271B" />
            <stop offset="18%" stopColor="#563C29" />
            <stop offset="88%" stopColor="#674934" />
            <stop offset="100%" stopColor="#7C5A41" />
          </linearGradient>

          <linearGradient id="midBridgeFace" x1="0%" y1="0%" x2="100%" y2="100%">
            <stop offset="0%" stopColor="#7C5A41" />
            <stop offset="50%" stopColor="#5E422E" />
            <stop offset="100%" stopColor="#463020" />
          </linearGradient>

          <linearGradient id="treadleLip" x1="0%" y1="0%" x2="0%" y2="100%">
            <stop offset="0%" stopColor="#76553D" />
            <stop offset="45%" stopColor="#563C29" />
            <stop offset="100%" stopColor="#342216" />
          </linearGradient>

          {/* Vulcanized rubber treadle surface */}
          <linearGradient id="rubberPad" x1="0%" y1="0%" x2="0%" y2="100%">
            <stop offset="0%" stopColor="#262930" />
            <stop offset="18%" stopColor="#1B1E23" />
            <stop offset="85%" stopColor="#15171C" />
            <stop offset="100%" stopColor="#101216" />
          </linearGradient>

          {/* Machined nickel / brushed aluminum gradients */}
          <linearGradient id="nickelHardware" x1="0%" y1="0%" x2="0%" y2="100%">
            <stop offset="0%" stopColor="#E2E8F0" />
            <stop offset="30%" stopColor="#94A3B8" />
            <stop offset="55%" stopColor="#CBD5E1" />
            <stop offset="80%" stopColor="#475569" />
            <stop offset="100%" stopColor="#1E293B" />
          </linearGradient>

          <linearGradient id="thumbscrewMetal" x1="0%" y1="0%" x2="100%" y2="0%">
            <stop offset="0%" stopColor="#475569" />
            <stop offset="22%" stopColor="#CBD5E1" />
            <stop offset="48%" stopColor="#F8FAFC" />
            <stop offset="76%" stopColor="#64748B" />
            <stop offset="100%" stopColor="#334155" />
          </linearGradient>

          {/* Spun aluminum knob top cap */}
          <radialGradient id="knobCapMetal" cx="38%" cy="32%" r="65%">
            <stop offset="0%" stopColor="#F1F5F9" />
            <stop offset="38%" stopColor="#CBD5E1" />
            <stop offset="72%" stopColor="#8592A4" />
            <stop offset="100%" stopColor="#475569" />
          </radialGradient>

          {/* Ribbed black knob skirt */}
          <radialGradient id="knobSkirtDark" cx="36%" cy="30%" r="70%">
            <stop offset="0%" stopColor="#3A3F4A" />
            <stop offset="45%" stopColor="#1E2128" />
            <stop offset="100%" stopColor="#0D0F12" />
          </radialGradient>

          {/* Red CHECK LED optical gradients */}
          <radialGradient id="ledActiveCore" cx="42%" cy="36%" r="58%">
            <stop offset="0%" stopColor="#FFF1F2" />
            <stop offset="25%" stopColor="#FF5252" />
            <stop offset="62%" stopColor="#DC2626" />
            <stop offset="100%" stopColor="#7F1D1D" />
          </radialGradient>

          <radialGradient id="ledOffGlass" cx="38%" cy="34%" r="62%">
            <stop offset="0%" stopColor="#7F1D1D" />
            <stop offset="45%" stopColor="#450A0A" />
            <stop offset="100%" stopColor="#1C0404" />
          </radialGradient>

          <radialGradient id="ledOpticalBloom" cx="50%" cy="50%" r="50%">
            <stop offset="0%" stopColor="#EF4444" stopOpacity="0.88" />
            <stop offset="42%" stopColor="#DC2626" stopOpacity="0.34" />
            <stop offset="100%" stopColor="#DC2626" stopOpacity="0" />
          </radialGradient>

          {/* Subtle powder-coat metallic grain filter */}
          <filter id="powderGrain" x="0%" y="0%" width="100%" height="100%">
            <feTurbulence type="fractalNoise" baseFrequency="0.85" numOctaves="3" stitchTiles="stitch" result="noise" />
            <feColorMatrix type="saturate" values="0" in="noise" result="grayNoise" />
            <feComponentTransfer in="grayNoise" result="faintNoise">
              <feFuncA type="linear" slope="0.065" />
            </feComponentTransfer>
            <feComposite in="faintNoise" in2="SourceGraphic" operator="in" />
          </filter>

          <filter id="knobDropShadow" x="-25%" y="-20%" width="160%" height="160%">
            <feDropShadow dx="4" dy="8" stdDeviation="5.5" floodColor="#090604" floodOpacity="0.72" />
          </filter>

          <filter id="treadleShadow" x="-10%" y="-10%" width="125%" height="130%">
            <feDropShadow dx="0" dy={pedalPressed ? '2' : '7'} stdDeviation={pedalPressed ? '2' : '5'} floodColor="#050302" floodOpacity="0.75" />
          </filter>
        </defs>

        {/* Top 9V DC Power Jack Barrel */}
        <g aria-hidden="true">
          <rect x="171" y="4" width="38" height="16" rx="3" fill="#181A1F" stroke="#334155" strokeWidth="1" />
          <rect x="177" y="7" width="26" height="6" rx="1.5" fill="#0A0C10" />
          <circle cx="190" cy="10" r="2.2" fill="#94A3B8" />
        </g>

        {/* Left Side 1/4" Output Jacks (Output A Mono & Output B Stereo) */}
        <g aria-hidden="true">
          {/* Output A (Mono) Jack */}
          <rect x="11" y="198" width="16" height="44" rx="2" fill="url(#nickelHardware)" stroke="#0F172A" strokeWidth="1" />
          <rect x="4" y="205" width="8" height="30" rx="1.5" fill="url(#nickelHardware)" stroke="#0F172A" strokeWidth="0.8" />
          <line x1="15" y1="204" x2="23" y2="204" stroke="#334155" strokeWidth="1" />
          <line x1="15" y1="236" x2="23" y2="236" stroke="#334155" strokeWidth="1" />

          {/* Output B (Stereo Inverted) Jack */}
          <rect x="11" y="274" width="16" height="44" rx="2" fill="url(#nickelHardware)" stroke="#0F172A" strokeWidth="1" />
          <rect x="4" y="281" width="8" height="30" rx="1.5" fill="url(#nickelHardware)" stroke="#0F172A" strokeWidth="0.8" />
          {params.stereoMode === 'stereo' && (
            <rect x="10" y="278" width="2.5" height="36" rx="1" fill="#F59E0B" opacity="0.8" />
          )}
        </g>

        {/* Right Side 1/4" Input Jack */}
        <g aria-hidden="true">
          <rect x="353" y="232" width="16" height="46" rx="2" fill="url(#nickelHardware)" stroke="#0F172A" strokeWidth="1" />
          <rect x="368" y="239" width="8" height="32" rx="1.5" fill="url(#nickelHardware)" stroke="#0F172A" strokeWidth="0.8" />
          <line x1="357" y1="239" x2="365" y2="239" stroke="#334155" strokeWidth="1" />
          <line x1="357" y1="271" x2="365" y2="271" stroke="#334155" strokeWidth="1" />
        </g>

        {/* Main Die-Cast Aluminum Enclosure Outer Shell */}
        <rect
          x="26"
          y="16"
          width="328"
          height="584"
          rx="20"
          fill="url(#chassisBody)"
          stroke="url(#chassisHighlightRim)"
          strokeWidth="3.5"
        />

        {/* Metallic Powder-Coat Micro-Grain Overlay */}
        <rect
          x="28"
          y="18"
          width="324"
          height="580"
          rx="18"
          fill="#FFFFFF"
          filter="url(#powderGrain)"
          pointerEvents="none"
        />

        {/* Top Inner Bevel Line */}
        <rect
          x="33"
          y="23"
          width="314"
          height="570"
          rx="15"
          fill="none"
          stroke="#C8A284"
          strokeOpacity="0.22"
          strokeWidth="1.2"
          pointerEvents="none"
        />

        {/* Upper Sloped Recessed Control Deck */}
        <rect
          x="42"
          y="34"
          width="296"
          height="160"
          rx="11"
          fill="url(#knobDeckRecess)"
          stroke="#2A1B12"
          strokeWidth="2"
        />
        <line x1="50" y1="193" x2="330" y2="193" stroke="#A67E60" strokeOpacity="0.38" strokeWidth="1.2" />

        {/* Subtle Top Silkscreen Model Header */}
        <text
          x="190"
          y="55"
          textAnchor="middle"
          fill="#F3ECE1"
          fillOpacity="0.86"
          fontSize="10.5"
          fontWeight="600"
          letterSpacing="2.8"
          className="font-mono"
        >
          BASS CHORUS · LOWTIDE CE-2B
        </text>

        {/* Three Interactive Boss-Style Rotary Knobs */}
        {KNOB_CONFIGS.map((knob) => {
          const val = params[knob.id];
          const angle = -135 + val * 270;
          const isFocused = activeKnob === knob.id || hoveredKnob === knob.id;

          return (
            <g
              key={knob.id}
              role="slider"
              tabIndex={0}
              aria-label={knob.label}
              aria-valuemin={0}
              aria-valuemax={100}
              aria-valuenow={Math.round(val * 100)}
              aria-valuetext={knob.formatValue(val)}
              className="cursor-ns-resize outline-none focus-visible:opacity-100"
              onPointerDown={(e) => handleKnobPointerDown(e, knob)}
              onPointerMove={handleKnobPointerMove}
              onPointerUp={handleKnobPointerUp}
              onPointerCancel={handleKnobPointerUp}
              onPointerEnter={() => setHoveredKnob(knob.id)}
              onPointerLeave={() => setHoveredKnob((prev) => (prev === knob.id ? null : prev))}
              onDoubleClick={() => onChange({ [knob.id]: knob.defaultValue })}
              onWheel={(e) => handleKnobWheel(e, knob)}
              onKeyDown={(e) => handleKnobKeyDown(e, knob)}
            >
              {/* Calibrated Radial Scale Ticks around Knob */}
              {TICK_ANGLES.map((tickDeg, idx) => {
                const rad = ((tickDeg - 90) * Math.PI) / 180;
                const rInner = 37;
                const rOuter = idx === 0 || idx === 5 || idx === 10 ? 43.5 : 41;
                const x1 = knob.cx + Math.cos(rad) * rInner;
                const y1 = knob.cy + Math.sin(rad) * rInner;
                const x2 = knob.cx + Math.cos(rad) * rOuter;
                const y2 = knob.cy + Math.sin(rad) * rOuter;
                return (
                  <line
                    key={tickDeg}
                    x1={x1}
                    y1={y1}
                    x2={x2}
                    y2={y2}
                    stroke="#F3ECE1"
                    strokeOpacity={idx === 0 || idx === 5 || idx === 10 ? 0.85 : 0.45}
                    strokeWidth={idx === 0 || idx === 5 || idx === 10 ? 1.5 : 1}
                    strokeLinecap="round"
                  />
                );
              })}

              {/* Focus / Active Precision Ring */}
              {isFocused && (
                <circle
                  cx={knob.cx}
                  cy={knob.cy}
                  r="45.5"
                  fill="none"
                  stroke="#F59E0B"
                  strokeOpacity="0.65"
                  strokeWidth="1.5"
                  strokeDasharray="3 3"
                />
              )}

              {/* Rotating Physical Boss Knob Assembly */}
              <g filter="url(#knobDropShadow)">
                {/* Base Contact Skirt Ring */}
                <circle cx={knob.cx} cy={knob.cy} r="32.5" fill="#0B0C0E" />

                <g transform={`rotate(${angle} ${knob.cx} ${knob.cy})`}>
                  {/* 24-Flute Knurled Obsidian Skirt */}
                  <circle cx={knob.cx} cy={knob.cy} r="30.5" fill="url(#knobSkirtDark)" stroke="#090A0C" strokeWidth="1" />
                  {FLUTE_ANGLES.map((fDeg) => {
                    const rad = (fDeg * Math.PI) / 180;
                    const x1 = knob.cx + Math.cos(rad) * 23;
                    const y1 = knob.cy + Math.sin(rad) * 23;
                    const x2 = knob.cx + Math.cos(rad) * 30.2;
                    const y2 = knob.cy + Math.sin(rad) * 30.2;
                    return (
                      <line
                        key={fDeg}
                        x1={x1}
                        y1={y1}
                        x2={x2}
                        y2={y2}
                        stroke="#475569"
                        strokeOpacity="0.42"
                        strokeWidth="1.7"
                      />
                    );
                  })}

                  {/* Inner Machined Chamfer Ring */}
                  <circle
                    cx={knob.cx}
                    cy={knob.cy}
                    r="22.5"
                    fill="#121418"
                    stroke="#334155"
                    strokeWidth="1"
                  />

                  {/* Brushed Aluminum Top Cap */}
                  <circle
                    cx={knob.cx}
                    cy={knob.cy}
                    r="19.5"
                    fill="url(#knobCapMetal)"
                    stroke="#E2E8F0"
                    strokeOpacity="0.65"
                    strokeWidth="0.9"
                  />

                  {/* Subtle Spun Lathe Concentric Grooves */}
                  <circle cx={knob.cx} cy={knob.cy} r="13.5" fill="none" stroke="#64748B" strokeOpacity="0.22" strokeWidth="0.6" />
                  <circle cx={knob.cx} cy={knob.cy} r="7.5" fill="none" stroke="#64748B" strokeOpacity="0.2" strokeWidth="0.6" />

                  {/* Signature White Silkscreen Pointer Line */}
                  <line
                    x1={knob.cx}
                    y1={knob.cy - 28.5}
                    x2={knob.cx}
                    y2={knob.cy - 7.5}
                    stroke="#FFFFFF"
                    strokeWidth="3.2"
                    strokeLinecap="round"
                  />
                  <line
                    x1={knob.cx}
                    y1={knob.cy - 28.5}
                    x2={knob.cx}
                    y2={knob.cy - 7.5}
                    stroke="#0F172A"
                    strokeOpacity="0.25"
                    strokeWidth="0.6"
                  />
                </g>
              </g>

              {/* Silkscreen Control Legend below Knob */}
              <text
                x={knob.cx}
                y="175"
                textAnchor="middle"
                fill="#F5EFE6"
                fontSize="11.5"
                fontWeight="600"
                letterSpacing="1.4"
                className="font-display"
              >
                {knob.label}
              </text>
            </g>
          );
        })}

        {/* Middle Deck: Recessed CHECK LED & Silkscreen Jack Arrows */}
        <g>
          <rect
            x="42"
            y="206"
            width="296"
            height="92"
            rx="6"
            fill="url(#midBridgeFace)"
            stroke="#362417"
            strokeWidth="1.2"
          />
          <line x1="46" y1="208" x2="334" y2="208" stroke="#BC9576" strokeOpacity="0.3" strokeWidth="1" />

          {/* Left I/O Legends */}
          <text x="54" y="226" fill="#F5EFE6" fontSize="8.5" fontWeight="600" letterSpacing="0.8" className="font-mono">
            ◄ OUTPUT A
          </text>
          <text x="64" y="237" fill="#E2D5C3" fillOpacity="0.78" fontSize="7.5" className="font-mono">
            (MONO)
          </text>
          <text
            x="54"
            y="286"
            fill={params.stereoMode === 'stereo' ? '#FDE68A' : '#F5EFE6'}
            fillOpacity={params.stereoMode === 'stereo' ? 1 : 0.6}
            fontSize="8.5"
            fontWeight="600"
            letterSpacing="0.8"
            className="font-mono"
          >
            ◄ OUTPUT B
          </text>

          {/* Right I/O Legend */}
          <text x="326" y="259" textAnchor="end" fill="#F5EFE6" fontSize="8.5" fontWeight="600" letterSpacing="0.8" className="font-mono">
            INPUT ◄
          </text>

          {/* CHECK Label */}
          <text
            x="190"
            y="228"
            textAnchor="middle"
            fill="#F5EFE6"
            fontSize="10"
            fontWeight="600"
            letterSpacing="2"
            className="font-mono"
          >
            CHECK
          </text>

          {/* Recessed Chrome LED Bezel */}
          <circle cx="190" cy="256" r="14.5" fill="#1C1410" stroke="#9A7659" strokeOpacity="0.35" strokeWidth="1" />
          <circle cx="190" cy="256" r="11.5" fill="url(#nickelHardware)" stroke="#0F172A" strokeWidth="1" />
          <circle cx="190" cy="256" r="9.2" fill="#110404" />

          {/* Active Optical Bloom Halo */}
          {params.engaged && (
            <circle
              cx="190"
              cy="256"
              r="34"
              fill="url(#ledOpticalBloom)"
              opacity={ledBreath}
              pointerEvents="none"
            />
          )}

          {/* Ruby Polycarbonate LED Dome */}
          <circle
            cx="190"
            cy="256"
            r="8.2"
            fill={params.engaged ? 'url(#ledActiveCore)' : 'url(#ledOffGlass)'}
            opacity={params.engaged ? 0.92 + ledBreath * 0.08 : 1}
          />
          {/* Overhead Specular Glass Glint */}
          <ellipse cx="187.4" cy="253.2" rx="2.7" ry="1.7" fill="#FFFFFF" opacity={params.engaged ? 0.78 : 0.28} />
        </g>

        {/* Lower Hinged Foot Pedal Switch Assembly */}
        <g
          role="button"
          tabIndex={0}
          aria-pressed={params.engaged}
          aria-label={params.engaged ? 'Bypass Bass Chorus Footswitch' : 'Engage Bass Chorus Footswitch'}
          className="cursor-pointer outline-none"
          onMouseDown={() => setPedalPressed(true)}
          onMouseUp={() => {
            setPedalPressed(false);
            onToggleBypass();
          }}
          onMouseLeave={() => setPedalPressed(false)}
          onKeyDown={(e) => {
            if (e.key === ' ' || e.key === 'Enter') {
              e.preventDefault();
              setPedalPressed(true);
              onToggleBypass();
              window.setTimeout(() => setPedalPressed(false), 120);
            }
          }}
        >
          {/* Recessed Hinge Well */}
          <rect x="40" y="308" width="300" height="276" rx="14" fill="#23160E" />
          {/* Side Pivot Pin Hints */}
          <rect x="33" y="328" width="7" height="14" rx="1.5" fill="#181A1F" />
          <rect x="340" y="328" width="7" height="14" rx="1.5" fill="#181A1F" />

          {/* Moving Hinged Treadle Plate */}
          <g transform={`translate(0, ${pedalPressed ? 3 : 0})`} filter="url(#treadleShadow)">
            {/* Cast Bronze Treadle Frame */}
            <rect
              x="44"
              y="312"
              width="292"
              height="266"
              rx="12"
              fill="url(#treadleLip)"
              stroke="#9C775B"
              strokeOpacity="0.45"
              strokeWidth="1.5"
            />

            {/* Vulcanized Ribbed Rubber Treadle Pad */}
            <rect
              x="54"
              y="322"
              width="272"
              height="218"
              rx="9"
              fill="url(#rubberPad)"
              stroke="#090A0D"
              strokeWidth="2"
            />

            {/* Upper Rubber Traction Grooves */}
            {[336, 344, 352, 360, 368].map((yPos) => (
              <line
                key={yPos}
                x1="66"
                y1={yPos}
                x2="314"
                y2={yPos}
                stroke="#2E333D"
                strokeWidth="2"
                strokeLinecap="round"
              />
            ))}

            {/* Central Recessed Rubber Nameplate */}
            <rect
              x="68"
              y="386"
              width="244"
              height="90"
              rx="5"
              fill="#14161B"
              stroke="#2C313B"
              strokeWidth="1.2"
            />
            <text
              x="190"
              y="421"
              textAnchor="middle"
              fill="#E8DFD1"
              fontSize="22"
              fontWeight="700"
              letterSpacing="1.6"
              className="font-display"
            >
              Bass Chorus
            </text>
            <line x1="94" y1="435" x2="286" y2="435" stroke="#8C6549" strokeOpacity="0.65" strokeWidth="1.2" />
            <text
              x="190"
              y="456"
              textAnchor="middle"
              fill="#A8A29E"
              fontSize="11"
              fontWeight="600"
              letterSpacing="2.6"
              className="font-mono"
            >
              LOWTIDE CE-2B · BBD
            </text>

            {/* Lower Rubber Traction Grooves */}
            {[494, 502, 510, 518, 526].map((yPos) => (
              <line
                key={yPos}
                x1="66"
                y1={yPos}
                x2="314"
                y2={yPos}
                stroke="#2E333D"
                strokeWidth="2"
                strokeLinecap="round"
              />
            ))}

            {/* Lower Cast Edge Accent & Knurled Thumbscrew */}
            <text
              x="190"
              y="557"
              textAnchor="middle"
              fill="#E6D8C5"
              fillOpacity="0.6"
              fontSize="8.5"
              letterSpacing="1.8"
              className="font-mono"
            >
              {params.engaged ? 'EFFECT ENGAGED — CLICK TO BYPASS' : 'BUFFERED BYPASS — CLICK TO ENGAGE'}
            </text>

            {/* Signature Silver Knurled Thumbscrew */}
            <rect x="172" y="570" width="36" height="19" rx="4" fill="url(#thumbscrewMetal)" stroke="#0F172A" strokeWidth="1" />
            {[177, 181, 185, 189, 193, 197, 201, 204].map((xKnurl) => (
              <line
                key={xKnurl}
                x1={xKnurl}
                y1="572"
                x2={xKnurl}
                y2="587"
                stroke="#1E293B"
                strokeOpacity="0.48"
                strokeWidth="1.1"
              />
            ))}
          </g>
        </g>
      </svg>
    </div>
  );
};
