import { Download, Trash2, XCircle } from 'lucide-react';
import { useEffect, useState } from 'react';
import './Library.css';

export const useLibrary = () => {
	const [library, setLibrary] = useState([]);

	const addToLibrary = (type, blob, prefix) => {
		const url = URL.createObjectURL(blob);
		setLibrary(prev => [{ id: Date.now(), type, url, name: `${prefix}_${new Date().toLocaleTimeString().replace(/:/g, '-')}`, date: new Date().toLocaleString() }, ...prev]);
	};

	const deleteLibItem = (id) => {
		setLibrary(prev => { const item = prev.find(i => i.id === id); if (item) URL.revokeObjectURL(item.url); return prev.filter(i => i.id !== id); });
	};

	const clearLibrary = () => {
		library.forEach(item => URL.revokeObjectURL(item.url));
		setLibrary([]);
	};

	const reset = () => {
		clearLibrary();
	};

	// Cleanup on unmount
	useEffect(() => {
		return () => {
			library.forEach(item => URL.revokeObjectURL(item.url));
		};
		// eslint-disable-next-line react-hooks/exhaustive-deps
	}, []);

	return {
		library,
		addToLibrary,
		deleteLibItem,
		clearLibrary,
		reset
	};
};

const Library = ({ library, deleteLibItem, clearLibrary }) => {
	return (
		<div className="library-layout">
			<div className="lib-header">
				<h3>Captured Media ({library.length})</h3>
				{library.length > 0 && (
					<button className="btn-clear" onClick={clearLibrary}>
						<XCircle size={16} /> Clear All
					</button>
				)}
			</div>

			{library.length === 0 ? (
				<div className="empty-state">No media captured yet.</div>
			) : (
				<div className="grid">
					{library.map(item => (
						<div key={item.id} className="lib-card">
							<div className="media-preview">
								{item.type === 'image' ? <img src={item.url} alt="snap" /> : <video src={item.url} controls />}
							</div>
							<div className="media-info">
								<div className="name" title={item.name}>{item.name}</div>
								<div className="date">{item.date}</div>
							</div>
							<div className="media-actions">
								<a href={item.url} download={item.name}><Download size={14} /></a>
								<button onClick={() => deleteLibItem(item.id)}><Trash2 size={14} /></button>
							</div>
						</div>
					))}
				</div>
			)}
		</div>
	);
};

export default Library;
