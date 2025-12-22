import { Download, Keyboard, Square, Trash2 } from 'lucide-react';
import { useEffect, useState } from 'react';
import './Keylogger.css';

export const useKeylogger = (sendCommand) => {
	const [keyLogs, setKeyLogs] = useState([]);
	const [isKeyloggerActive, setIsKeyloggerActive] = useState(false);

	const processKeylogData = (prevLogs, rawInput) => {
		let newLogs = [...prevLogs];
		if (newLogs.length === 0) {
			newLogs.push({ time: new Date().toLocaleTimeString(), text: "", isLocked: false });
		}
		let lastIndex = newLogs.length - 1;
		let lastRow = newLogs[lastIndex];

		if (lastRow.isLocked) {
			newLogs.push({ time: new Date().toLocaleTimeString(), text: "", isLocked: false });
			lastIndex = newLogs.length - 1;
			lastRow = newLogs[lastIndex];
		}

		let currentText = lastRow.text;
		// Updated regex to capture [Token], newlines, or single chars
		const tokens = rawInput.match(/(\[.*?\])|(\n)|([\s\S])/g) || [];

		tokens.forEach(token => {
			if (token === '[BACKSPACE]') {
				if (currentText.length > 0) {
					// Check if the text ends with a token block like [SHIFT] or [CTRL]
					const tokenMatch = currentText.match(/(\[.*?\])$/);
					if (tokenMatch) {
						currentText = currentText.slice(0, -tokenMatch[0].length);
					} else {
						currentText = currentText.slice(0, -1);
					}
				} else {
					if (newLogs.length > 1) {
						const prevRowIndex = newLogs.length - 2;
						if (!newLogs[prevRowIndex].isLocked) {
							newLogs.pop();
							lastIndex = newLogs.length - 1;
							lastRow = newLogs[lastIndex];
							currentText = lastRow.text;

							// Apply same backspace logic to previous row
							const tokenMatch = currentText.match(/(\[.*?\])$/);
							if (tokenMatch) {
								currentText = currentText.slice(0, -tokenMatch[0].length);
							} else if (currentText.length > 0) {
								currentText = currentText.slice(0, -1);
							}
						}
					}
				}
			}
			else if (token === '[SPACE]') {
				currentText += ' ';
			}
			else if (token === '[TAB]') {
				currentText += '    ';
			}
			else if (token === '[ENTER]' || token === '\n') {
				newLogs[lastIndex].text = currentText;
				newLogs.push({ time: "", text: "", isLocked: false });
				lastIndex = newLogs.length - 1;
				lastRow = newLogs[lastIndex];
				currentText = "";
			}
			else if (token.length > 1 && token.startsWith('[') && token.endsWith(']')) {
				currentText += token;
			}
			else {
				currentText += token.toLowerCase();
			}
		});

		if (newLogs.length > 0) {
			newLogs[newLogs.length - 1].text = currentText;
		}
		return newLogs;
	};

	const handleMessage = (data) => {
		setKeyLogs(prev => processKeylogData(prev, data));
	};

	const handleToggleKeylogger = () => {
		if (isKeyloggerActive) {
			sendCommand('keylog stop');
			setIsKeyloggerActive(false);
		} else {
			sendCommand('keylog start');
			setIsKeyloggerActive(true);
			setKeyLogs(prev => {
				const lockedLogs = prev.map(log => ({ ...log, isLocked: true }));
				return [...lockedLogs, { time: new Date().toLocaleTimeString(), text: "", isLocked: false }];
			});
		}
	};

	const reset = () => {
		setKeyLogs([]);
		setIsKeyloggerActive(false);
	};

	return {
		keyLogs,
		setKeyLogs,
		isKeyloggerActive,
		handleToggleKeylogger,
		handleMessage,
		reset
	};
};

const Keylogger = ({
	isKeyloggerActive,
	handleToggleKeylogger,
	keyLogs,
	setKeyLogs,
	keyLogEndRef
}) => {
	useEffect(() => {
		keyLogEndRef.current?.scrollIntoView({ behavior: "smooth" });
	}, [keyLogs, keyLogEndRef]);

	return (
		<div className="keylogger-layout">
			<div className="process-controls">
				<h3><Keyboard size={18} /> Live Keylogger</h3>
				<div className="control-group">
					<label>Monitor Control</label>
					<div className="input-row">
						<button
							onClick={handleToggleKeylogger}
							className={isKeyloggerActive ? "btn-stop-stream" : "btn-go"}
							style={{ width: '100%' }}
						>
							{isKeyloggerActive ? <><Square size={16} fill="white" /> Stop Capture</> : <><Keyboard size={16} /> Start Capture</>}
						</button>
					</div>
				</div>
				<div className="control-group">
					<label>Data Actions</label>
					<div className="quick-actions">
						<div className="quick-actions">
							<button onClick={() => {
								const textContent = keyLogs.map(k => {
									const timeStr = k.time ? `[${k.time}]` : `          `;
									return `${timeStr} ${k.text}`;
								}).join('\n');
								const blob = new Blob([textContent], { type: 'text/plain' });
								const url = URL.createObjectURL(blob);
								const a = document.createElement('a');
								a.href = url;
								a.download = `Keylog_${new Date().toLocaleTimeString().replace(/:/g, '-')}.txt`;
								a.click();
							}}><Download size={14} /> Export</button>
						</div>

						<button onClick={() => setKeyLogs([])}><Trash2 size={14} /> Clear</button>
					</div>
				</div>
			</div>

			<div className="list-container">
				<div className="list-header-row">
					<div className="col-time">Timestamp</div>
					<div className="col-content">Keystroke Content</div>
				</div>

				<div className="list-body-scroll">
					{keyLogs.length === 0 && (
						<div style={{
							height: '100%', display: 'flex', flexDirection: 'column',
							alignItems: 'center', justifyContent: 'center',
							color: 'var(--text-dim)', opacity: 0.5
						}}>
							<Keyboard size={40} style={{ marginBottom: 10 }} />
							<span>System Ready. Press Start to Capture.</span>
						</div>
					)}

					{keyLogs.map((row, index) => (
						<div key={index} className="list-item">
							<div className="col-time">
								<span className="ts-gray">{row.time}</span>
							</div>
							<div className="col-content">
								{row.text === "" && index !== keyLogs.length - 1 ?
									<span style={{ opacity: 0.3, fontStyle: 'italic', fontSize: '0.8rem' }}>(No Input)</span> :
									row.text
								}
								{index === keyLogs.length - 1 && isKeyloggerActive && <span className="cursor-blink">_</span>}
							</div>
						</div>
					))}

					<div ref={keyLogEndRef} />
				</div>
			</div>
		</div>
	);
};

export default Keylogger;
