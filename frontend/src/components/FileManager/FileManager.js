import {
	ChevronDown,
	ChevronRight,
	CornerUpLeft,
	Download,
	FileText,
	Folder,
	HardDrive,
	Plus,
	Search,
	Trash2,
	Upload
} from 'lucide-react';
import { useRef, useState } from 'react';
import './FileManager.css';

export const useFileManager = (sendCommand, requestConfirm, socket) => {
	const [files, setFiles] = useState([]);
	const [currentPath, setCurrentPath] = useState("");
	const [treeCache, setTreeCache] = useState({});
	const [expandedFolders, setExpandedFolders] = useState(new Set());
	const [drives, setDrives] = useState([]);
	const [searchQuery, setSearchQuery] = useState("");

	const downloadStateRef = useRef({
		isReceiving: false,
		fileName: "",
		totalSize: 0,
		receivedSize: 0,
		chunks: []
	});

	const handleMessage = (data) => {
		if (data.startsWith('file_list:')) {
			try {
				const jsonStr = data.substring(10);
				const res = JSON.parse(jsonStr);
				if (!res.error) {
					const path = res.path;
					const items = res.files;

					if (path === "") setDrives(items);

					setTreeCache(prev => ({ ...prev, [path]: items }));

					if (path === currentPath || currentPath === "" || path === currentPath + "\\") {
						setFiles(items);
						if (path !== "") setCurrentPath(path);
						if (path !== "") syncSidebarWithPath(path);
					}
				}
			} catch (e) { console.error(e); }
		}
	};

	// Hàm xử lý gói tin Binary tải về từ C++ (Header + Data)
	const handleFileChunk = async (data) => {
		try {
			let buffer;
			if (data instanceof Blob) {
				buffer = await data.arrayBuffer();
			} else {
				buffer = data;
			}

			const view = new DataView(buffer);
			const state = downloadStateRef.current;

			// TRƯỜNG HỢP 1: Bắt đầu file mới (Nhận gói Header)
			if (!state.isReceiving) {
				// Cấu trúc Header từ C++: [4 bytes NameLen] [8 bytes FileSize] [FileName] ...

				// 1. Đọc độ dài tên file (4 bytes)
				const nameLen = view.getUint32(0, true); // little-endian

				// 2. Đọc tổng kích thước file (8 bytes - BigInt)
				// Lưu ý: getBigUint64 trả về BigInt, cần chuyển về Number để cộng trừ
				const totalSize = Number(view.getBigUint64(4, true));

				// 3. Đọc tên file
				const decoder = new TextDecoder();
				const fileName = decoder.decode(buffer.slice(12, 12 + nameLen));

				// 4. Khởi tạo trạng thái download
				state.isReceiving = true;
				state.fileName = fileName;
				state.totalSize = totalSize;
				state.receivedSize = 0;
				state.chunks = [];

				console.log(`[Download Start] File: ${fileName}, Size: ${totalSize}`);

				// 5. Kiểm tra xem trong gói Header này có dính kèm dữ liệu file không?
				// Header size = 4 + 8 + nameLen
				const headerSize = 12 + nameLen;

				if (buffer.byteLength > headerSize) {
					// Nếu có dữ liệu thừa sau tên file, đó là chunk đầu tiên
					const firstChunk = buffer.slice(headerSize);
					state.chunks.push(firstChunk);
					state.receivedSize += firstChunk.byteLength;
				}
			}
			// TRƯỜNG HỢP 2: Đang nhận dữ liệu (Data Chunks)
			else {
				state.chunks.push(buffer);
				state.receivedSize += buffer.byteLength;
			}

			// TRƯỜNG HỢP 3: Kiểm tra hoàn tất
			// Cập nhật tiến trình (bạn có thể set state để hiện progress bar nếu muốn)
			// setDownloadProgress((state.receivedSize / state.totalSize) * 100);

			if (state.receivedSize >= state.totalSize) {
				console.log(`[Download Complete] ${state.fileName}`);

				// 1. Gộp tất cả chunk thành 1 Blob hoàn chỉnh
				const fullFile = new Blob(state.chunks);

				// 2. Tải xuống trình duyệt
				const url = URL.createObjectURL(fullFile);
				const a = document.createElement('a');
				a.href = url;
				a.download = state.fileName;
				document.body.appendChild(a);
				a.click();
				document.body.removeChild(a);
				URL.revokeObjectURL(url);

				// 3. Reset trạng thái để chờ file tiếp theo
				downloadStateRef.current = {
					isReceiving: false,
					fileName: "",
					totalSize: 0,
					receivedSize: 0,
					chunks: []
				};
			}

		} catch (e) {
			console.error("Stream/Download Error:", e);
			// Reset nếu lỗi để tránh kẹt
			downloadStateRef.current = { isReceiving: false, fileName: "", totalSize: 0, receivedSize: 0, chunks: [] };
		}
	};

	const handleFileNavigate = (path) => {
		setSearchQuery("");
		if (!path) sendCommand('file run list');
		else sendCommand(`file run list ${path}`);
	};

	const handleFileDownload = (name) => {
		let fullPath = currentPath;
		if (!fullPath.endsWith('\\') && fullPath !== "") fullPath += '\\';
		fullPath += name;
		sendCommand(`file run download ${fullPath}`);
	};

	const handleFileDelete = (name) => {
		let fullPath = currentPath;
		if (!fullPath.endsWith('\\') && fullPath !== "") fullPath += '\\';
		fullPath += name;
		requestConfirm(`file run delete ${fullPath}`, `DELETE "${name}"`);
	}

	const handleCreateFile = () => {
		if (!currentPath || currentPath === "") {
			alert("Cannot create file in root directory. Please open a Drive/Folder first.");
			return;
		}
		const name = window.prompt("Enter name for new file (e.g. new_text.txt):", "New File.txt");
		if (!name || name.trim() === "") return;

		let fullPath = currentPath;
		if (!fullPath.endsWith('\\')) fullPath += '\\';
		fullPath += name.trim();
		sendCommand(`file run create ${fullPath}`);
		setTimeout(() => sendCommand(`file run list ${currentPath}`), 1000)
	}

	const handleUploadFile = (e) => {
		const file = e.target.files[0];
		if (!file) return;

		let fullPath = currentPath;
		if (!fullPath.endsWith('\\') && fullPath !== "") fullPath += '\\';
		fullPath += file.name;

		sendCommand(`file run upload ${fullPath} ${file.size}`);
		setTimeout(() => {
			if (socket) socket.send(file);
		}, 100);
		setTimeout(() => sendCommand(`file run list ${currentPath}`), 1000)
	};

	const handleGoUp = () => {
		if (!currentPath || currentPath.length <= 3) {
			handleFileNavigate("");
		} else {
			let parts = currentPath.split('\\');
			if (parts[parts.length - 1] === "") parts.pop();
			parts.pop();
			let newPath = parts.join('\\');
			if (!newPath.endsWith('\\')) newPath += '\\';
			handleFileNavigate(newPath);
		}
	}

	const syncSidebarWithPath = (fullPath) => {
		if (!fullPath) return;
		const parts = fullPath.split('\\').filter(p => p);
		const newExpanded = new Set(expandedFolders);
		let currentBuild = "";
		parts.forEach((part, index) => {
			if (index === 0) {
				currentBuild = part;
				if (!currentBuild.endsWith('\\')) currentBuild += '\\';
			} else {
				currentBuild += (currentBuild.endsWith('\\') ? '' : '\\') + part;
			}
			newExpanded.add(currentBuild);
		});
		setExpandedFolders(prev => {
			const next = new Set(prev);
			newExpanded.forEach(p => next.add(p));
			return next;
		});
	};

	const reset = () => {
		setCurrentPath("");
		setDrives([]);
		setTreeCache({});
		setExpandedFolders(new Set());
		setFiles([]);
	};

	return {
		files,
		currentPath,
		setCurrentPath,
		treeCache,
		expandedFolders,
		setExpandedFolders,
		drives,
		searchQuery,
		setSearchQuery,
		handleMessage,
		handleFileChunk,
		handleFileNavigate,
		handleFileDownload,
		handleFileDelete,
		handleCreateFile,
		handleUploadFile,
		handleGoUp,
		reset
	};
};

const FileManager = ({
	currentPath,
	setCurrentPath,
	searchQuery,
	setSearchQuery,
	drives,
	files,
	expandedFolders,
	setExpandedFolders,
	treeCache,
	sendCommand,
	handleGoUp,
	handleCreateFile,
	handleUploadFile,
	handleFileDownload,
	handleFileDelete,
	handleFileNavigate
}) => {

	// Helper function moved from App.js
	const formatBytes = (bytes, decimals = 2) => {
		if (!+bytes) return ''; // Folder hoặc 0
		const k = 1024;
		const dm = decimals < 0 ? 0 : decimals;
		const sizes = ['B', 'KB', 'MB', 'GB', 'TB'];
		const i = Math.floor(Math.log(bytes) / Math.log(k));
		return `${parseFloat((bytes / Math.pow(k, i)).toFixed(dm))} ${sizes[i]}`;
	};

	const FileTreeNode = ({ item, level }) => {
		const isExpanded = expandedFolders.has(item.path);
		const children = treeCache[item.path] || [];
		const folderChildren = children.filter(f => f.is_directory);

		const handleToggle = (e) => {
			e.stopPropagation();
			const next = new Set(expandedFolders);
			if (isExpanded) {
				next.delete(item.path);
			} else {
				next.add(item.path);
				sendCommand(`file run list ${item.path}`);
			}
			setExpandedFolders(next);
		};

		const handleSelect = (e) => {
			e.stopPropagation();
			setCurrentPath(item.path);
			sendCommand(`file run list ${item.path}`);
			setExpandedFolders(prev => new Set(prev).add(item.path));
		};

		return (
			<div className="tree-branch">
				<div
					className={`tree-node ${currentPath === item.path ? 'selected' : ''}`}
					style={{ paddingLeft: `${level * 20}px` }}
					onClick={handleSelect}
				>
					<span
						className="toggle-icon"
						onClick={handleToggle}
						style={{ opacity: 1 }}
					>
						{isExpanded ? <ChevronDown size={14} /> : <ChevronRight size={14} />}
					</span>

					<span className="node-icon">
						{level === 0 ? <HardDrive size={16} color="#3b82f6" /> :
							<Folder size={16} fill={isExpanded ? "#fbbf24" : "#fbbf24"} color="#fbbf24" />}
					</span>

					<span className="node-name">{item.name.replace(/\\/g, '')}</span>
				</div>

				{isExpanded && (
					<div className="tree-children">
						{folderChildren.map((child, idx) => (
							<FileTreeNode key={idx} item={child} level={level + 1} />
						))}
					</div>
				)}
			</div>
		);
	};

	return (
		<div className="explorer-container">
			{/* 1. Address Bar & Toolbar (Top) */}
			<div className="explorer-header">
				<div className="nav-controls">
					<button className="nav-btn" onClick={handleGoUp} title="Up"><CornerUpLeft size={16} /></button>
					<button className="nav-btn" onClick={() => {
						sendCommand('file run list')
						setCurrentPath('This PC')
					}} title="This PC"><HardDrive size={16} /></button>
				</div>
				<div className="address-bar">
					<span className="addr-icon"><Folder size={14} /></span>
					<input
						value={currentPath || "This PC"}
						readOnly
						className="addr-input"
					/>
				</div>
				<div className="search-box">
					<Search size={14} />
					<input
						placeholder={currentPath
							? `Search ${currentPath.split('\\').pop()}`
							: 'This PC'
						}
						value={searchQuery}
						onChange={(e) => setSearchQuery(e.target.value)}
					/>
				</div>
			</div>

			{/* 2. Main Split View */}
			<div className="explorer-body">
				{/* CỘT TRÁI: Tree View */}
				<div className="explorer-sidebar">
					<div className="tree-root">
						<div className="tree-header">This PC</div>
						{drives.map((drive, idx) => (
							<FileTreeNode key={idx} item={drive} level={0} />
						))}
					</div>
				</div>

				{/* CỘT PHẢI: File List (Grid/Details) */}
				<div className="explorer-content">
					{/* Action Bar nhỏ */}
					<div className="content-toolbar">
						<div className="tool-group">
							<button className="tool-btn" onClick={handleCreateFile}><Plus size={14} /> New</button>
							<label className="tool-btn">
								<Upload size={14} /> Upload
								<input type="file" hidden onChange={handleUploadFile} />
							</label>
						</div>
					</div>

					{/* Bảng danh sách file */}
					<div className="file-grid-view">
						<div className="file-row header">
							<div className="col-name">Name</div>
							<div className="col-date">Date Modified</div>
							<div className="col-type">Type</div>
							<div className="col-size">Size</div>
							<div className="col-act">Actions</div>
						</div>

						{files
							.filter(file => file.name.toLowerCase().includes(searchQuery.toLowerCase()))
							.map((file, idx) => (
								<div
									key={idx}
									className="file-row item"
									onDoubleClick={() => {
										if (file.is_directory) {
											console.log("Navigating to:", file.path);
											handleFileNavigate(file.path);
										}
									}}
								>
									<div className="col-name">
										{file.is_directory ?
											<Folder size={18} fill="#fbbf24" color="#fbbf24" className="icon-margin" /> :
											<FileText size={18} color="#64748b" className="icon-margin" />
										}
										{file.name}
									</div>
									<div className="col-date">-</div>
									<div className="col-type">
										{file.is_directory ? 'File folder' : 'File'}
									</div>
									<div className="col-size">
										{file.is_directory ? '' : formatBytes(file.size)}
									</div>

									<div className="col-act">
										{!file.is_directory && (
											<button
												className="icon-btn download"
												title="Download"
												onClick={(e) => {
													e.stopPropagation();
													handleFileDownload(file.name);
												}}
												style={{ marginRight: '5px' }}
											>
												<Download size={14} />
											</button>
										)}

										<button
											className="icon-btn delete"
											title="Delete"
											onClick={(e) => {
												e.stopPropagation();
												handleFileDelete(file.name)
											}}
										>
											<Trash2 size={14} />
										</button>
									</div>
								</div>
							))}

						{files.length === 0 && <div className="empty-folder">This folder is empty.</div>}
					</div>

					{/* Footer status bar */}
					<div className="explorer-footer">
						<span>{files.length} items</span>
						<span>|</span>
						<span>{files.filter(f => !f.is_directory).length} files, {files.filter(f => f.is_directory).length} folders</span>
					</div>
				</div>
			</div>
		</div>
	);
};

export default FileManager;
