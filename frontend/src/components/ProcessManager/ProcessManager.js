import { Command, Download, Trash2 } from 'lucide-react';
import { useEffect, useRef, useState } from 'react';
import './ProcessManager.css';

export const useProcessManager = (sendCommand) => {
	const [processLogs, setProcessLogs] = useState([]);
	const [startAppName, setStartAppName] = useState('');
	const [stopAppName, setStopAppName] = useState('');

	const handleMessage = (data) => {
		const timestamp = new Date().toLocaleTimeString();
		setProcessLogs(prev => [...prev, `[${timestamp}] ${data}`]);
	};

	const reset = () => {
		setProcessLogs([]);
		setStartAppName('');
		setStopAppName('');
	};

	return {
		processLogs,
		setProcessLogs,
		startAppName,
		setStartAppName,
		stopAppName,
		setStopAppName,
		handleMessage,
		reset
	};
};

const ProcessManager = ({
	startAppName,
	setStartAppName,
	stopAppName,
	setStopAppName,
	sendCommand,
	processLogs,
	setProcessLogs,
	handleExportLogs
}) => {
	const processLogEndRef = useRef(null);

	useEffect(() => {
		processLogEndRef.current?.scrollIntoView({ behavior: "smooth" });
	}, [processLogs]);

	return (
		<div className="process-layout">
			<div className="process-controls">
				<h3><Command size={18} /> Application Manager</h3>
				<div className="control-group">
					<label>Start Process</label>
					<div className="input-row">
						<input
							placeholder="e.g. notepad, calc"
							value={startAppName}
							onChange={e => setStartAppName(e.target.value)}
							onKeyDown={e => e.key === 'Enter' && sendCommand(`process run start ${startAppName}`)}
						/>
						<button onClick={() => sendCommand(`process run start ${startAppName}`)} className="btn-go">Run</button>
					</div>
				</div>
				<div className="control-group">
					<label>Stop Process</label>
					<div className="input-row">
						<input
							placeholder="e.g. chrome.exe"
							value={stopAppName}
							onChange={e => setStopAppName(e.target.value)}
							onKeyDown={e => e.key === 'Enter' && sendCommand(`process run stop ${stopAppName}`)}
						/>
						<button onClick={() => sendCommand(`process run stop ${stopAppName}`)} className="btn-kill">Kill</button>
					</div>
				</div>
				<div className="control-group">
					<label>Actions</label>
					<div className="quick-actions">
						<button onClick={() => sendCommand('process run list apps')}>Apps</button>
						<button onClick={() => sendCommand('process run list processes')}>Procs</button>
					</div>
				</div>
			</div>
			<div className="process-terminal">
				<div className="terminal-header">
					<span>TERMINAL OUTPUT</span>
					<div className="term-actions">
						<button onClick={() => handleExportLogs(processLogs, 'Process')} title="Export Log">
							<Download size={16} />
						</button>
						<button onClick={() => setProcessLogs([])} title="Clear Log">
							<Trash2 size={16} />
						</button>
					</div>
				</div>
				<div className="terminal-body">
					{processLogs.map((log, i) => (<div key={i} className="log-line">{log}</div>))}
					<div ref={processLogEndRef} />
				</div>
			</div>
		</div>
	);
};

export default ProcessManager;
