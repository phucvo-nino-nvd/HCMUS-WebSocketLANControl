import { useEffect, useRef, useState } from 'react';
import './App.css';

// Components & Hooks
import ConfirmModal from './components/ConfirmModal/ConfirmModal';
import ConnectionBar from './components/ConnectionBar/ConnectionBar';
import FileManager, { useFileManager } from './components/FileManager/FileManager';
import Keylogger, { useKeylogger } from './components/Keylogger/Keylogger';
import Library, { useLibrary } from './components/Library/Library';
import NetworkScanner, { useNetworkScanner } from './components/NetworkScanner/NetworkScanner';
import Overview, { useOverview } from './components/Overview/Overview';
import ProcessManager, { useProcessManager } from './components/ProcessManager/ProcessManager';
import ScreenStream, { useScreenStream } from './components/ScreenStream/ScreenStream';
import Sidebar from './components/Sidebar/Sidebar';
import WifiTools, { useWifiTools } from './components/WifiTools/WifiTools';

function App() {
	// --- Connection State ---
	const [ip, setIp] = useState('127.0.0.1');
	const [port, setPort] = useState('8080');
	const [socket, setSocket] = useState(null);
	const [isConnected, setIsConnected] = useState(false);
	const socketRef = useRef(null);

	// --- UI State ---
	const [activeTab, setActiveTab] = useState('overview');
	const activeTabRef = useRef('overview');
	const [activeScanTab, setActiveScanTab] = useState('direct');
	const [showConfirm, setShowConfirm] = useState(false);
	const [pendingAction, setPendingAction] = useState({ cmd: '', label: '' });

	// --- Refs for Auto Scroll ---
	const processLogEndRef = useRef(null);
	const wifiLogEndRef = useRef(null);
	const keyLogEndRef = useRef(null);

	// --- Helper Functions ---
	const sendCommand = (cmd) => { if (socketRef.current && socketRef.current.readyState === WebSocket.OPEN) socketRef.current.send(cmd); };

	const requestConfirm = (cmd, label) => {
		setPendingAction({ cmd, label });
		setShowConfirm(true);
	};

	const confirmAction = () => {
		if (pendingAction.cmd) {
			sendCommand(pendingAction.cmd);
			if (activeTab === "files")
				setTimeout(() => sendCommand(`file run list ${fileManager.currentPath}`), 1000)
		}
		setShowConfirm(false);
	};

	const handleExportLogs = (logs, prefix) => {
		if (!logs || logs.length === 0) {
			alert("No logs to export!");
			return;
		}
		const content = logs.join('\n');
		const blob = new Blob([content], { type: 'text/plain' });
		const url = URL.createObjectURL(blob);
		const a = document.createElement('a');
		a.href = url;
		a.download = `${prefix}_Log_${new Date().toLocaleTimeString().replace(/:/g, '-')}.txt`;
		a.click();
		setTimeout(() => URL.revokeObjectURL(url), 1000);
	};

	// --- Initialize Hooks ---
	const library = useLibrary();
	const screenStream = useScreenStream(sendCommand, library.addToLibrary);
	const fileManager = useFileManager(sendCommand, requestConfirm, socketRef.current);
	const processManager = useProcessManager(sendCommand);
	const keylogger = useKeylogger(sendCommand);
	const wifiTools = useWifiTools(sendCommand);
	const overview = useOverview();
	const scanner = useNetworkScanner();

	// --- Effects ---
	useEffect(() => { processLogEndRef.current?.scrollIntoView({ behavior: "smooth" }); }, [processManager.processLogs]);
	useEffect(() => { wifiLogEndRef.current?.scrollIntoView({ behavior: "smooth" }); }, [wifiTools.wifiLogs]);
	useEffect(() => { keyLogEndRef.current?.scrollIntoView({ behavior: "smooth" }); }, [keylogger.keyLogs]);

	useEffect(() => {
		activeTabRef.current = activeTab;
	}, [activeTab]);

	useEffect(() => {
		let interval;
		if (activeTab === 'overview' && isConnected) {
			sendCommand('sysinfo run getall');
			interval = setInterval(() => {
				sendCommand('sysinfo run getall');
			}, 2000);
		}
		if (activeTab === 'files' && isConnected) {
			sendCommand('file run list');
		}
		return () => clearInterval(interval);
		// eslint-disable-next-line react-hooks/exhaustive-deps
	}, [activeTab, isConnected]);

	// --- Connection Logic ---
	const connect = (targetIp, targetPort) => {
		if (socketRef.current) socketRef.current.close();
		if (socket) socket.close();

		const ws = new WebSocket(`ws://${targetIp}:${targetPort}`);
		ws.binaryType = "arraybuffer";
		socketRef.current = ws;

		ws.onopen = () => {
			setIsConnected(true);
			setIp(targetIp);
			setPort(targetPort);
			processManager.reset();
			wifiTools.reset();
			keylogger.reset();
		};

		ws.onclose = () => {
			cleanupSession();
			socketRef.current = null;
		};

		ws.onerror = () => {
			alert("Connection Failed");
			cleanupSession();
			socketRef.current = null;
		};

		ws.onmessage = (event) => {
			const data = event.data;

			if (data instanceof ArrayBuffer) {
				if (screenStream.streamStatusRef.current !== 'idle') {
					screenStream.handleImageStream(data);
				} else {
					fileManager.handleFileChunk(data);
				}
			}
			else if (typeof data === 'string') {
				const currentTab = activeTabRef.current;

				if (data.startsWith('{') && data.includes('sys_info') && currentTab === "overview") {
					overview.handleMessage(data);
				}
				else if (data.startsWith('file_list:')) {
					fileManager.handleMessage(data);
				}
				else if (data.startsWith('file_delete:') || data.startsWith('file_create:')) {
					// handled by refresh
				}
				else if (currentTab === 'keylogger') {
					keylogger.handleMessage(data);
				}
				else if (currentTab === 'wifi') {
					wifiTools.handleMessage(data);
				}
				else {
					processManager.handleMessage(data);
				}
			}
		};

		setSocket(ws);
	};

	const disconnect = () => { socketRef.current?.close(); cleanupSession(); };

	const cleanupSession = () => {
		setIsConnected(false);
		setSocket(null);
		setActiveTab("overview");

		// Reset all hooks
		screenStream.reset();
		processManager.reset();
		wifiTools.reset();
		keylogger.reset();
		library.reset();
		fileManager.reset();
		scanner.reset();
	};

	const handleManualConnect = () => { if (socketRef.current) { socketRef.current.close(); setSocket(null); } setTimeout(() => connect(ip, port), 100); };
	const handleSelectDevice = (deviceIp) => { if (socketRef.current) { socketRef.current.close(); setSocket(null); } setIp(deviceIp); setPort(scanner.scanPort); setTimeout(() => connect(deviceIp, scanner.scanPort), 100); };

	if (!isConnected) {
		return (
			<NetworkScanner
				activeScanTab={activeScanTab}
				setActiveScanTab={setActiveScanTab}
				ip={ip}
				setIp={setIp}
				port={port}
				setPort={setPort}
				handleManualConnect={handleManualConnect}
				// Scanner Hook Props
				subnet={scanner.subnet}
				setSubnet={scanner.setSubnet}
				scanPort={scanner.scanPort}
				setScanPort={scanner.setScanPort}
				isScanning={scanner.isScanning}
				startScan={scanner.startScan}
				currentScanIp={scanner.currentScanIp}
				scanProgress={scanner.scanProgress}
				foundDevices={scanner.foundDevices}
				handleSelectDevice={handleSelectDevice}
			/>
		);
	}

	return (
		<div className="app-container">
			<ConnectionBar ip={ip} port={port} disconnect={disconnect} />

			<div className="main-body">
				<Sidebar
					activeTab={activeTab}
					setActiveTab={setActiveTab}
					isConnected={isConnected}
					requestConfirm={requestConfirm}
				/>

				<main className="content fade-in" key={activeTab}>
					{activeTab === 'overview' && <Overview sysInfo={overview.sysInfo} />}

					{activeTab === 'process' && (
						<ProcessManager
							startAppName={processManager.startAppName}
							setStartAppName={processManager.setStartAppName}
							stopAppName={processManager.stopAppName}
							setStopAppName={processManager.setStopAppName}
							sendCommand={sendCommand}
							processLogs={processManager.processLogs}
							setProcessLogs={processManager.setProcessLogs}
							handleExportLogs={handleExportLogs}
						/>
					)}

					{activeTab === 'stream' && (
						<ScreenStream
							streamStatus={screenStream.streamStatus}
							handleStartStream={screenStream.handleStartStream}
							handleStopStream={screenStream.handleStopStream}
							handleTakeSnapshot={screenStream.handleTakeSnapshot}
							imgRef={screenStream.imgRef}
							canvasRef={screenStream.canvasRef}
							fps={screenStream.fps}
							isControlActive={screenStream.isControlActive}
							toggleControl={screenStream.toggleControl}
							inputHandlers={screenStream.inputHandlers}
						/>
					)}

					{activeTab === 'library' && (
						<Library
							library={library.library}
							deleteLibItem={library.deleteLibItem}
							clearLibrary={library.clearLibrary}
						/>
					)}

					{activeTab === 'keylogger' && (
						<Keylogger
							isKeyloggerActive={keylogger.isKeyloggerActive}
							handleToggleKeylogger={keylogger.handleToggleKeylogger}
							keyLogs={keylogger.keyLogs}
							setKeyLogs={keylogger.setKeyLogs}
							keyLogEndRef={keyLogEndRef}
						/>
					)}

					{activeTab === 'files' && (
						<FileManager
							currentPath={fileManager.currentPath}
							setCurrentPath={fileManager.setCurrentPath} // Needed for tree click
							searchQuery={fileManager.searchQuery}
							setSearchQuery={fileManager.setSearchQuery}
							drives={fileManager.drives}
							files={fileManager.files}
							expandedFolders={fileManager.expandedFolders}
							setExpandedFolders={fileManager.setExpandedFolders}
							treeCache={fileManager.treeCache}
							sendCommand={sendCommand}
							handleGoUp={fileManager.handleGoUp}
							handleCreateFile={fileManager.handleCreateFile}
							handleUploadFile={fileManager.handleUploadFile}
							handleFileDownload={fileManager.handleFileDownload}
							handleFileDelete={fileManager.handleFileDelete}
							handleFileNavigate={fileManager.handleFileNavigate}
						/>
					)}

					{activeTab === 'wifi' && (
						<WifiTools
							sendCommand={sendCommand}
							wifiLogs={wifiTools.wifiLogs}
							setWifiLogs={wifiTools.setWifiLogs}
							handleExportLogs={handleExportLogs}
						/>
					)}
				</main>
			</div>

			<ConfirmModal
				showConfirm={showConfirm}
				setShowConfirm={setShowConfirm}
				pendingAction={pendingAction}
				confirmAction={confirmAction}
			/>
		</div>
	);
}

export default App;
