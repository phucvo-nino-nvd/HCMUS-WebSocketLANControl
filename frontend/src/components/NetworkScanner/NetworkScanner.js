import {
	Activity,
	ArrowRight,
	FileText,
	Github,
	HardDrive,
	Keyboard,
	Loader2,
	Monitor,
	Search,
	Shield,
	Square,
	Video,
	Wifi
} from 'lucide-react';
import { useRef, useState } from 'react';
import './NetworkScanner.css';

export const useNetworkScanner = () => {
	const [subnet, setSubnet] = useState('192.168.1');
	const [scanPort, setScanPort] = useState('8080');
	const [isScanning, setIsScanning] = useState(false);
	const [foundDevices, setFoundDevices] = useState([]);
	const [scanProgress, setScanProgress] = useState(0);
	const [currentScanIp, setCurrentScanIp] = useState('');
	const isScanningRef = useRef(false);

	const stopScan = () => {
		setIsScanning(false);
		isScanningRef.current = false;
		setScanProgress(0);
		setCurrentScanIp('Stopped');
	};

	const startScan = async () => {
		if (isScanning) { stopScan(); return; }
		let baseIP = subnet.trim();
		if (!baseIP.endsWith('.')) baseIP += '.';
		if (baseIP.split('.').length !== 4) { alert("Subnet err!"); return; }

		setIsScanning(true);
		isScanningRef.current = true;
		setFoundDevices([]);
		setScanProgress(0);

		const total = 254;
		let checked = 0;

		const checkDevice = (ipAddr) => {
			return new Promise((resolve) => {
				if (!isScanningRef.current) { resolve(null); return; }
				let isResolved = false;
				try {
					const ws = new WebSocket(`ws://${ipAddr}:${scanPort}`);
					const timer = setTimeout(() => {
						if (!isResolved) { isResolved = true; try { ws.close(); } catch (e) { } resolve(null); }
					}, 2000);
					ws.onopen = () => {
						if (!isResolved) { isResolved = true; clearTimeout(timer); try { ws.close(); } catch (e) { } resolve({ ip: ipAddr, status: 'Online' }); }
					};
					ws.onerror = () => { if (!isResolved) { isResolved = true; clearTimeout(timer); try { ws.close(); } catch (e) { } resolve(null); } };
				} catch (e) { resolve(null); }
			});
		};

		const batchSize = 5;
		for (let i = 1; i <= total; i += batchSize) {
			if (!isScanningRef.current) break;
			const batchPromises = [];
			for (let j = i; j < i + batchSize && j <= total; j++) {
				if (!isScanningRef.current) break;
				const targetIp = `${baseIP}${j}`;
				setCurrentScanIp(targetIp);
				batchPromises.push(checkDevice(targetIp));
			}
			const results = await Promise.all(batchPromises);
			if (!isScanningRef.current) break;
			const found = results.filter(r => r !== null);
			if (found.length > 0) {
				setFoundDevices(prev => {
					const newDevs = found.filter(f => !prev.some(p => p.ip === f.ip));
					return [...prev, ...newDevs];
				});
			}
			checked += batchPromises.length;
			setScanProgress(Math.round((checked / total) * 100));
			await new Promise(r => setTimeout(r, 100));
		}
		setIsScanning(false);
		isScanningRef.current = false;
		setScanProgress(100);
		setCurrentScanIp(isScanningRef.current ? 'Done' : 'Stopped');
	};

	const reset = () => {
		setIsScanning(false);
		isScanningRef.current = false;
		setFoundDevices([]);
		setScanProgress(0);
		setCurrentScanIp('');
	};

	return {
		subnet, setSubnet,
		scanPort, setScanPort,
		isScanning,
		foundDevices,
		scanProgress,
		currentScanIp,
		startScan,
		stopScan,
		reset
	};
};

const NetworkScanner = ({
	activeScanTab,
	setActiveScanTab,
	ip,
	setIp,
	port,
	setPort,
	handleManualConnect,
	subnet,
	setSubnet,
	scanPort,
	setScanPort,
	isScanning,
	startScan,
	currentScanIp,
	scanProgress,
	foundDevices,
	handleSelectDevice
}) => {
	return (
		<div className="login-layout">
			{/* HEADER */}
			<header className="login-header">
				<div className="logo">
					<Activity color="var(--accent)" />
					<span>GHOST<small>RAT</small></span>
				</div>
				<div className="header-status">
					<div className="status-dot"></div> Server Status: Online
				</div>
			</header>

			{/* PHẦN 1: HERO SECTION (Chứa khung đăng nhập) */}
			<div className="hero-section">
				<div className="scanner-card">
					<div className="scanner-header">
						<div className="logo-glow"><Activity size={40} color="var(--accent)" /></div>
						<h1 className="glitch-text" data-text="GHOST RAT">GHOST<small>RAT</small></h1>
						<p>Remote Administration Protocol</p>
					</div>

					<div className="scan-tabs">
						<button className={`tab-btn ${activeScanTab === 'direct' ? 'active' : ''}`} onClick={() => setActiveScanTab('direct')}>Connect</button>
						<button className={`tab-btn ${activeScanTab === 'scan' ? 'active' : ''}`} onClick={() => setActiveScanTab('scan')}>Discovery</button>
					</div>

					<div className="scanner-body">
						{/* TAB CONNECT */}
						{activeScanTab === 'direct' && (
							<div className="tab-content fade-in">
								<div className="input-group-vertical">
									<label>Target IP Address</label>
									<input className="input-lg" value={ip} onChange={e => setIp(e.target.value)} placeholder="192.168.1.x" />
								</div>
								<div className="input-group-vertical">
									<label>Port</label>
									<input className="input-lg" value={port} onChange={e => setPort(e.target.value)} placeholder="8080" />
								</div>
								<button className="btn-main" onClick={handleManualConnect}>ESTABLISH CONNECTION <ArrowRight size={18} /></button>
							</div>
						)}

						{/* TAB DISCOVERY */}
						{activeScanTab === 'scan' && (
							<div className="tab-content fade-in">
								<div className="scan-inputs-row">
									<div className="field-group"><label>Subnet</label><input value={subnet} onChange={e => setSubnet(e.target.value)} placeholder="192.168.1" /></div>
									<div className="field-group"><label>Port</label><input value={scanPort} onChange={e => setScanPort(e.target.value)} placeholder="8080" style={{ width: '70px' }} /></div>
									<button className={`btn-icon ${isScanning ? 'scanning' : ''}`} onClick={startScan}>{isScanning ? <Square size={18} fill="var(--accent)" /> : <Search />}</button>
								</div>
								{isScanning && (
									<div className="scan-status" style={{ display: 'flex', flexDirection: 'column', gap: '5px' }}>
										<div className="scan-meta" style={{ display: 'flex', justifyContent: 'space-between' }}>
											<span className="scan-text"><Loader2 size={14} className="spin" /> Checking: <span className="neon-text">{currentScanIp}</span></span>
											<span className="scan-percent">{scanProgress}%</span>
										</div>
										<div className="progress-track"><div className="progress-fill" style={{ width: `${scanProgress}%` }}></div></div>
									</div>
								)}
								<div className="scan-results-box">
									{foundDevices.length === 0 && !isScanning && (<div className="empty-msg"><Search size={32} opacity={0.2} /><span>Ready to scan local network</span></div>)}
									{foundDevices.map((dev, idx) => (
										<div key={idx} className="device-row" onClick={() => handleSelectDevice(dev.ip)}>
											<div className="dev-icon-box"><Monitor size={18} /></div>
											<div className="dev-details"><span className="ip">{dev.ip}</span><span className="status">Online</span></div>
											<ArrowRight size={16} className="arrow" />
										</div>
									))}
								</div>
							</div>
						)}
					</div>
					<div className="scanner-footer">
						<span>System Ready • v2.5.0 Stable</span>
					</div>
				</div>

				<div className="scroll-indicator">
					<span>View System Capabilities</span>
					<div className="arrow-down"></div>
				</div>
			</div>

			{/* PHẦN 2: FEATURES SECTION */}
			<div className="login-features-section">
				<h2>SYSTEM CAPABILITIES</h2>
				<div className="feature-grid-large">
					<div className="l-card">
						<Video size={40} className="lc-icon" />
						<h3>HD Surveillance</h3>
						<p>High-performance H.264 streaming for Desktop & Webcam. Includes real-time recording, snapshots, and full remote control (Mouse/Keyboard).</p>
					</div>
					<div className="l-card">
						<FileText size={40} className="lc-icon" />
						<h3>Advanced File Manager</h3>
						<p>Complete access to the remote file system. Browse drives, upload/download files, delete data, and manage directories seamlessly.</p>
					</div>
					<div className="l-card">
						<HardDrive size={40} className="lc-icon" />
						<h3>System Control</h3>
						<p>Real-time monitoring of CPU, RAM, and Disk usage. Full Process Manager to list, start, and kill running applications.</p>
					</div>
					<div className="l-card">
						<Keyboard size={40} className="lc-icon" />
						<h3>Keylogger Engine</h3>
						<p>Silent keystroke logging algorithm. Captures user input in real-time and supports log history export for analysis.</p>
					</div>
					<div className="l-card">
						<Wifi size={40} className="lc-icon" />
						<h3>WiFi Extraction</h3>
						<p>Silent recovery of saved WLAN profiles and security keys directly from the target machine's registry.</p>
					</div>
					<div className="l-card">
						<Activity size={40} className="lc-icon" />
						<h3>Network Discovery</h3>
						<p>Built-in network scanner to detect other available devices on the local network for rapid deployment and connection.</p>
					</div>
				</div>
			</div>

			<footer className="login-footer">
				<div className="footer-content">
					<div className="footer-left">
						<span className="brand">&copy; 2025 Ghost Security Inc.</span>
						<span className="separator">•</span>
						<span className="version">v2.5.0 Stable</span>
					</div>

					<div className="footer-center">
						<div className="status-item">
							<div className="status-dot blink"></div>
							<span>SYSTEM OPERATIONAL</span>
						</div>
					</div>

					<div className="footer-links">
						<button className="footer-link"><FileText size={14} /> Docs</button>
						<button className="footer-link"><Shield size={14} /> Privacy</button>
						<button className="footer-link"><Github size={14} /> Source</button>
					</div>
				</div>
			</footer>
		</div>
	);
};

export default NetworkScanner;
