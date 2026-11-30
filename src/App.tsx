import { useCallback, useState } from 'react';
import { ChorusParams } from './audio/bassChorusEngine';
import { StompboxPedal } from './components/StompboxPedal';

const DEFAULT_PARAMS: ChorusParams = {
  effectLevel: 0.62,
  rate: 0.49,
  depth: 0.58,
  engaged: true,
  crossoverHz: 120,
  stereoMode: 'stereo',
};

export default function App() {
  const [params, setParams] = useState<ChorusParams>(DEFAULT_PARAMS);

  const handleParamChange = useCallback((patch: Partial<ChorusParams>) => {
    setParams((prev) => ({ ...prev, ...patch }));
  }, []);

  const handleToggleBypass = useCallback(() => {
    setParams((prev) => ({ ...prev, engaged: !prev.engaged }));
  }, []);

  return (
    <div className="min-h-screen w-full bg-[#0B0D12] flex flex-col items-center justify-between p-4">
      <main className="flex-1 flex items-center justify-center w-full">
        <StompboxPedal
          params={params}
          onChange={handleParamChange}
          onToggleBypass={handleToggleBypass}
        />
      </main>
      <footer className="py-2 text-center text-xs text-slate-400">
        Created by{' '}
        <a
          href="https://hgtech.info"
          target="_blank"
          rel="noopener noreferrer"
          className="text-slate-200 underline decoration-slate-600 underline-offset-4 hover:text-amber-300 transition-colors"
        >
          hgtech.info
        </a>
      </footer>
    </div>
  );
}
