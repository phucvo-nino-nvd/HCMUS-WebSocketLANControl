import { Camera, Image as ImageIcon, Monitor, MousePointer, Square } from 'lucide-react';
import { useEffect, useRef, useState } from 'react';
import './ScreenStream.css';
/* global VideoDecoder, EncodedVideoChunk */

// Định nghĩa cho việc mkcontrol
const INPUT_TYPE = {
	MOUSE_MOVE: 1,
	MOUSE_DOWN: 2,
	MOUSE_UP: 3,
	MOUSE_WHEEL: 4,
	KEY_DOWN: 5,
	KEY_UP: 6
};

const MOUSE_BTN = {
	LEFT: 0,
	RIGHT: 1,
	MIDDLE: 2
};

function isH264Keyframe(data) {
	const bytes = new Uint8Array(data);
	for (let i = 0; i < bytes.length - 4; i++) {
		if ((bytes[i] === 0 && bytes[i + 1] === 0 && bytes[i + 2] === 1) ||
			(bytes[i] === 0 && bytes[i + 1] === 0 && bytes[i + 2] === 0 && bytes[i + 3] === 1)) {
			const nalType = bytes[i + (bytes[i + 2] === 1 ? 3 : 4)] & 0x1F;
			if (nalType === 5 || nalType === 7) return true;
		}
	}
	return false;
}

export const useScreenStream = (sendCommand, addToLibrary) => {
	const [streamStatus, setStreamStatus] = useState('idle');
	const streamStatusRef = useRef('idle');
	const imgRef = useRef(null);
	const canvasRef = useRef(null);
	const videoDecoderRef = useRef(null);
	const mediaRecorderRef = useRef(null);
	const chunksRef = useRef([]);

	// FPS
	const [fps, setFps] = useState(0);
	const frameCountRef = useRef(0);
	const lastFpsTimeRef = useRef(performance.now());
	const lastSentRef = useRef(0);

	const [isControlActive, setIsControlActive] = useState(false);

	useEffect(() => {
		streamStatusRef.current = streamStatus;
	}, [streamStatus]);

	const handleMouseMove = (e) => {
		if (!isControlActive) return;
		const target = canvasRef.current || imgRef.current;
		if (!target) return;

		e.preventDefault();

		const now = Date.now();
		if (now - lastSentRef.current < 40) return; // Limit to ~25fps
		lastSentRef.current = now;

		const rect = target.getBoundingClientRect();
		const x = e.clientX - rect.left;
		const y = e.clientY - rect.top;
		const w = rect.width;
		const h = rect.height;

		const buffer = new ArrayBuffer(17);
		const view = new DataView(buffer);

		view.setUint8(0, INPUT_TYPE.MOUSE_MOVE);
		view.setFloat32(1, x, true);
		view.setFloat32(5, y, true);
		view.setFloat32(9, w, true);
		view.setFloat32(13, h, true);

		sendCommand(buffer);
	};

	const handleMouseDown = (e) => {
		if (!isControlActive) return;
		const target = canvasRef.current || imgRef.current;
		if (!target) return;

		e.preventDefault();
		if (e.currentTarget && e.currentTarget.focus) {
			e.currentTarget.focus();
		}

		const rect = target.getBoundingClientRect();
		const x = e.clientX - rect.left;
		const y = e.clientY - rect.top;
		const w = rect.width;
		const h = rect.height;

		let btn = MOUSE_BTN.LEFT;
		if (e.button === 2) btn = MOUSE_BTN.RIGHT;
		if (e.button === 1) btn = MOUSE_BTN.MIDDLE;

		const buffer = new ArrayBuffer(18);
		const view = new DataView(buffer);

		view.setUint8(0, INPUT_TYPE.MOUSE_DOWN);
		view.setUint8(1, btn);
		view.setFloat32(2, x, true);
		view.setFloat32(6, y, true);
		view.setFloat32(10, w, true);
		view.setFloat32(14, h, true);

		sendCommand(buffer);
	};

	const handleMouseUp = (e) => {
		if (!isControlActive) return;
		e.preventDefault();

		let btn = MOUSE_BTN.LEFT;
		if (e.button === 2) btn = MOUSE_BTN.RIGHT;
		if (e.button === 1) btn = MOUSE_BTN.MIDDLE;

		const buffer = new ArrayBuffer(2);
		const view = new DataView(buffer);

		view.setUint8(0, INPUT_TYPE.MOUSE_UP);
		view.setUint8(1, btn);

		sendCommand(buffer);
	};

	const handleWheel = (e) => {
		if (!isControlActive) return;
		e.preventDefault();

		const buffer = new ArrayBuffer(5);
		const view = new DataView(buffer);
		const delta = Math.sign(e.deltaY) * -120;

		view.setUint8(0, INPUT_TYPE.MOUSE_WHEEL);
		view.setInt32(1, delta, true);

		sendCommand(buffer);
	};

	const handleKeyDown = (e) => {
		if (!isControlActive) return;
		e.preventDefault();

		const buffer = new ArrayBuffer(5);
		const view = new DataView(buffer);

		view.setUint8(0, INPUT_TYPE.KEY_DOWN);
		view.setUint32(1, e.keyCode, true);

		sendCommand(buffer);
	};

	const handleKeyUp = (e) => {
		if (!isControlActive) return;
		e.preventDefault();

		const buffer = new ArrayBuffer(5);
		const view = new DataView(buffer);

		view.setUint8(0, INPUT_TYPE.KEY_UP);
		view.setUint32(1, e.keyCode, true);

		sendCommand(buffer);
	};

	const toggleControl = () => {
		if (!isControlActive) {
			sendCommand("mkcontrol start");
		} else {
			sendCommand("mkcontrol stop");
		}
		setIsControlActive(!isControlActive);
	};

	const initDecoder = () => {
		if (videoDecoderRef.current) return;

		const decoder = new VideoDecoder({
			output: (frame) => {
				const now = performance.now();
				frameCountRef.current++;
				if (now - lastFpsTimeRef.current >= 1000) {
					const elapsed = now - lastFpsTimeRef.current;
					setFps(Math.round((frameCountRef.current * 1000) / elapsed));
					frameCountRef.current = 0;
					lastFpsTimeRef.current = now;
				}

				if (canvasRef.current) {
					const canvas = canvasRef.current;
					if (canvas.width !== frame.displayWidth || canvas.height !== frame.displayHeight) {
						canvas.width = frame.displayWidth;
						canvas.height = frame.displayHeight;
					}
					const ctx = canvas.getContext('2d');
					ctx.drawImage(frame, 0, 0);
				}
				frame.close();
			},
			error: (e) => console.error("Decoder error", e)
		});

		decoder.configure({
			codec: "avc1.42001e",
			optimizeForLatency: true
		});

		videoDecoderRef.current = decoder;
	};

	const handleImageStream = async (data) => {
		const currentStatus = streamStatusRef.current;

		if (currentStatus === 'snapshotting') {
			if (!videoDecoderRef.current) initDecoder();

			try {
				const buffer = data instanceof Blob ? await data.arrayBuffer() : data;
				const chunk = new EncodedVideoChunk({
					type: isH264Keyframe(buffer) ? "key" : "delta",
					timestamp: performance.now() * 1000,
					data: new Uint8Array(buffer)
				});

				if (videoDecoderRef.current.state === "configured") {
					videoDecoderRef.current.decode(chunk);
				}

				setTimeout(() => {
					if (canvasRef.current) {
						canvasRef.current.toBlob((imgBlob) => {
							if (imgBlob) {
								addToLibrary('image', imgBlob, 'Snapshot_AutoSave');
								const url = URL.createObjectURL(imgBlob);
								if (imgRef.current) {
									const previousURL = imgRef.current.dataset.lastUrl;
									if (previousURL) URL.revokeObjectURL(previousURL);
									imgRef.current.src = url;
									imgRef.current.dataset.lastUrl = url;
								}
								setStreamStatus('snapshot_view');
							}
						}, 'image/jpeg');
					}
				}, 100);
			} catch (e) { console.error(e); }
			return;
		}

		if (currentStatus === 'streaming' || currentStatus === 'webcam') {
			if (!videoDecoderRef.current) initDecoder();

			try {
				const buffer = data instanceof Blob ? await data.arrayBuffer() : data;
				const chunk = new EncodedVideoChunk({
					type: isH264Keyframe(buffer) ? "key" : "delta",
					timestamp: performance.now() * 1000,
					data: new Uint8Array(buffer)
				});

				if (videoDecoderRef.current.state === "configured") {
					videoDecoderRef.current.decode(chunk);
				}
			} catch (e) { console.error(e); }
		}
	};

	const handleTakeSnapshot = () => {
		if (streamStatus === 'streaming' || streamStatus === 'webcam') {
			if (canvasRef.current) {
				canvasRef.current.toBlob((imgBlob) => {
					if (imgBlob) {
						addToLibrary('image', imgBlob, 'Snapshot_AutoSave');
						alert("Snapshot saved to Library");
					}
				}, 'image/jpeg');
			}
		} else {
			setStreamStatus('snapshotting');
			sendCommand('screenshot');
		}
	};

	const handleStartStream = (type) => {
		setStreamStatus(type === 'screen' ? 'streaming' : 'webcam');
		sendCommand(type === 'screen' ? 'stream start screen' : 'stream start webcam');

		frameCountRef.current = 0;
		lastFpsTimeRef.current = performance.now();

		if (videoDecoderRef.current) {
			videoDecoderRef.current.close();
			videoDecoderRef.current = null;
		}

		setTimeout(() => {
			if (canvasRef.current) {
				try {
					const stream = canvasRef.current.captureStream(30);
					let mimeType = 'video/webm';
					if (MediaRecorder.isTypeSupported('video/webm; codecs=vp9')) mimeType = 'video/webm; codecs=vp9';

					const recorder = new MediaRecorder(stream, { mimeType, videoBitsPerSecond: 5000000 });
					chunksRef.current = [];
					recorder.ondataavailable = (e) => { if (e.data.size > 0) chunksRef.current.push(e.data); };
					recorder.onstop = () => {
						if (chunksRef.current.length > 0) {
							const blob = new Blob(chunksRef.current, { type: mimeType });
							addToLibrary('video', blob, 'StreamRecord_AutoSave');
						}
					};
					recorder.start(1000);
					mediaRecorderRef.current = recorder;
				} catch (e) { console.error("Recorder error:", e); }
			}
		}, 500);
	};

	const handleStopStream = (type) => {
		sendCommand(type === 'screen' ? 'stream stop screen' : 'stream stop webcam');
		sendCommand("mkcontrol stop");
		setIsControlActive(false);
		setStreamStatus('idle');

		if (videoDecoderRef.current) {
			videoDecoderRef.current.close();
			videoDecoderRef.current = null;
		}

		if (imgRef.current) {
			imgRef.current.removeAttribute('src');
			const lastUrl = imgRef.current.dataset.lastUrl;
			if (lastUrl) URL.revokeObjectURL(lastUrl);
		}

		if (mediaRecorderRef.current && mediaRecorderRef.current.state === 'recording') {
			mediaRecorderRef.current.stop();
		}

		setFps(0);
	};

	const reset = () => {
		setIsControlActive(false);
		setStreamStatus('idle');
		if (videoDecoderRef.current) {
			videoDecoderRef.current.close();
			videoDecoderRef.current = null;
		}
		if (imgRef.current && imgRef.current.dataset.lastUrl) {
			URL.revokeObjectURL(imgRef.current.dataset.lastUrl);
		}
	};

	return {
		streamStatus,
		streamStatusRef,
		imgRef,
		canvasRef,
		handleImageStream,
		handleTakeSnapshot,
		handleStartStream,
		handleStopStream,
		reset,
		fps,
		isControlActive,
		toggleControl,
		inputHandlers: {
			onMouseMove: handleMouseMove,
			onMouseDown: handleMouseDown,
			onMouseUp: handleMouseUp,
			onWheel: handleWheel,
			onKeyDown: handleKeyDown,
			onKeyUp: handleKeyUp,
			onContextMenu: (e) => isControlActive && e.preventDefault()
		}
	};
};

const ScreenStream = ({
	streamStatus,
	handleStartStream,
	handleStopStream,
	handleTakeSnapshot,
	imgRef,
	canvasRef,
	fps,
	isControlActive,
	toggleControl,
	inputHandlers
}) => {
	return (
		<div className="stream-layout">
			<div className="stream-header">
				<div className="left-controls">
					{streamStatus === 'idle' ? (
						<>
							<button onClick={() => handleStartStream('screen')}><Monitor size={16} /> Screen</button>
							<button onClick={() => handleStartStream('webcam')}><Camera size={16} /> Webcam</button>
							<button onClick={handleTakeSnapshot} className="btn-snap"><ImageIcon size={16} /> Snapshot</button>
						</>
					) : (
						<>
							<button onClick={() => handleStopStream(streamStatus === 'streaming' ? 'screen' : 'webcam')} className="btn-stop-stream"><Square size={16} fill="white" /> Stop & Save</button>

							{streamStatus === 'streaming' && (
								<button
									onClick={toggleControl}
									className={`btn-control ${isControlActive ? 'active' : ''}`}
									style={{
										background: isControlActive ? '#22c55e' : 'transparent',
										border: isControlActive ? 'none' : '1px solid var(--border)',
										color: isControlActive ? 'white' : 'var(--text)'
									}}
								>
									<MousePointer size={16} /> {isControlActive ? 'Control ON' : 'Remote Control'}
								</button>
							)}
						</>
					)}
				</div>
				<div className="status-indicator">
					{(streamStatus === 'streaming' || streamStatus === 'webcam') && (
						<>
							<span style={{ marginRight: '10px', color: '#00ff00', fontWeight: 'bold', fontFamily: 'monospace' }}>
								{fps} FPS
							</span>
							<span className="rec-badge">● REC</span>
						</>
					)}
				</div>
			</div>

			<div
				className="viewport"
				style={{ outline: 'none', position: 'relative' }}
			>
				<canvas
					ref={canvasRef}
					tabIndex={0}
					className="stream-video"
					style={{
						display: (streamStatus === 'streaming' || streamStatus === 'webcam') ? 'block' : 'none',
						maxWidth: '100%', maxHeight: '100%',
						outline: 'none'
					}}
					onMouseMove={inputHandlers.onMouseMove}
					onMouseDown={inputHandlers.onMouseDown}
					onMouseUp={inputHandlers.onMouseUp}
					onWheel={inputHandlers.onWheel}
					onContextMenu={inputHandlers.onContextMenu}
					onKeyDown={inputHandlers.onKeyDown}
					onKeyUp={inputHandlers.onKeyUp}
				/>

				<img
					ref={imgRef}
					tabIndex={0}
					alt="Snapshot View"
					className="stream-image"
					style={{
						display: (streamStatus === 'snapshot_view') ? 'block' : 'none',
						maxWidth: '100%', maxHeight: '100%',
						outline: 'none'
					}}
					draggable="false"
					onMouseMove={inputHandlers.onMouseMove}
					onMouseDown={inputHandlers.onMouseDown}
					onMouseUp={inputHandlers.onMouseUp}
					onWheel={inputHandlers.onWheel}
					onContextMenu={inputHandlers.onContextMenu}
					onKeyDown={inputHandlers.onKeyDown}
					onKeyUp={inputHandlers.onKeyUp}
				/>

				{streamStatus === 'idle' && <div className="placeholder">NO SIGNAL</div>}
			</div>

			<div className="hint-text">
				{streamStatus === 'streaming' || streamStatus === 'webcam' ? "Recording active. Stop to save video." : "Auto-saves to Library."}
			</div>
		</div>
	);
};

export default ScreenStream;
