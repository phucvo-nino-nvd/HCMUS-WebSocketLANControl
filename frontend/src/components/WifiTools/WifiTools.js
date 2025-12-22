import { Download, Trash2, Wifi } from 'lucide-react';
import { useEffect, useRef, useState } from 'react';
import './WifiTools.css';

export const useWifiTools = (sendCommand) => {
	const [wifiLogs, setWifiLogs] = useState([]);

	const handleMessage = (data) => {
		const timestamp = new Date().toLocaleTimeString();
		setWifiLogs(prev => [...prev, `[${timestamp}] ${data}`]);
	};

	const reset = () => {
		setWifiLogs([]);
	};

	return {
		wifiLogs,
		setWifiLogs,
		handleMessage,
		reset
	};
};

const WifiTools = ({
	sendCommand,
	wifiLogs,
	setWifiLogs,
	handleExportLogs
}) => {
	const wifiLogEndRef = useRef(null);

	useEffect(() => {
		wifiLogEndRef.current?.scrollIntoView({ behavior: "smooth" });
	}, [wifiLogs]);

	return (
		<div className="process-layout">
			<div className="process-controls" style={{ gridTemplateColumns: 'repeat(3, 1fr)' }}>
				<h3><Wifi size={18} /> WiFi Tools</h3>

				<div className="control-group">
					<label>Discovery</label>
					<button
						onClick={() => sendCommand('wifi run getall')}
						style={{ width: '100%', background: 'var(--accent)', color: 'white', padding: '8px' }}
					>
						Scan Profiles
					</button>
				</div>

				<div className="control-group">
					<label>Dump Credentials</label>
					<button
						onClick={() => sendCommand('wifi run passall')}
						className="btn-kill"
						style={{ width: '100%' }}
					>
						Get All Passwords
					</button>
				</div>

				<div className="control-group">
					<label>Specific Target</label>
					<div className="input-row">
						<input id="wifiNameInput" placeholder="Profile Name" />
						<button onClick={() => sendCommand(`wifi run pass ${document.getElementById('wifiNameInput').value}`)}>
							Get Key
						</button>
					</div>
				</div>
			</div>

			<div className="process-terminal">
				<div className="terminal-header">
					<span>WIFI LOG</span>
					<div className="term-actions">
						<button onClick={() => handleExportLogs(wifiLogs, 'Wifi')} title="Export Log">
							<Download size={16} />
						</button>
						<button onClick={() => setWifiLogs([])} title="Clear Log">
							<Trash2 size={16} />
						</button>
					</div>
				</div>
				<div className="terminal-body">
					{wifiLogs.map((log, i) => (<div key={i} className="log-line">{log}</div>))}
					<div ref={wifiLogEndRef} />
				</div>
			</div>
		</div>
	);
};

export default WifiTools;
