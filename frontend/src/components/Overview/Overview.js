import { Activity, Cpu, Disc, Monitor } from 'lucide-react';
import { useState } from 'react';
import './Overview.css';

export const useOverview = () => {
	const [sysInfo, setSysInfo] = useState({
		ram_load: 0, ram_total: 0,
		cpu_load: 0,
		disk_info: "C:|0|0|0",
		username: "Unknown", pcname: "Unknown"
	});

	const handleMessage = (data) => {
		if (data.startsWith('{') && data.includes('sys_info')) {
			try {
				const info = JSON.parse(data);
				setSysInfo(info);
			} catch (e) {
				console.error("JSON Parse error", e);
			}
		}
	};

	return {
		sysInfo,
		handleMessage
	};
};

const Overview = ({ sysInfo }) => {
	return (
		<div className="overview-layout">
			<h2 style={{ borderBottom: '1px solid var(--border)', paddingBottom: '10px' }}>SYSTEM MONITOR</h2>

			<div className="stats-grid">
				{/* CPU Card */}
				<div className="stat-card">
					<div className="stat-header"><Cpu size={20} /> <span>CPU USAGE</span></div>
					<div className="stat-circle" style={{ '--p': sysInfo.cpu_load, '--c': '#ef4444' }}>
						<span>{sysInfo.cpu_load}%</span>
					</div>
					<div className="stat-detail">
						<span className="live-dot"></span> {sysInfo.cpu_name}
					</div>
				</div>

				{/* RAM Card */}
				<div className="stat-card">
					<div className="stat-header"><Activity size={20} /> <span>RAM MEMORY</span></div>
					<div className="stat-circle" style={{ '--p': sysInfo.ram_load, '--c': '#00f2ff' }}>
						<span>{sysInfo.ram_load}%</span>
					</div>
					<div className="stat-detail">
						<span className="live-dot"></span> {((sysInfo.ram_load / 100) * sysInfo.ram_total).toFixed(1)}GB / {sysInfo.ram_total}GB
					</div>
				</div>

				{/* DISK Card */}
				<div className="stat-card">
					<div className="stat-header"><Disc size={20} /> <span>DISK (C:)</span></div>
					<div className="stat-circle" style={{ '--p': sysInfo.disk_info.split('|')[1], '--c': '#f59e0b' }}>
						<span>{sysInfo.disk_info.split('|')[1]}%</span>
					</div>
					<div className="stat-detail">
						<span className="live-dot"></span> Used: {sysInfo.disk_info.split('|')[2]} / {sysInfo.disk_info.split('|')[3]}
					</div>
				</div>

				{/* SYSTEM Card */}
				<div className="stat-card">
					<div className="stat-header"><Monitor size={20} /> <span>SYSTEM INFO</span></div>
					<div className="sys-info-list">
						<div className="sys-info-item">
							<span>User:</span> <b style={{ color: 'var(--text)' }}>{sysInfo.username}</b>
						</div>
						<div className="sys-info-item">
							<span>PC Name:</span> <b style={{ color: 'var(--text)' }}>{sysInfo.pcname}</b>
						</div>
						<div className="sys-info-item">
							<span>Status:</span> <b style={{ color: 'var(--success)' }}>Online</b>
						</div>
					</div>
				</div>
			</div>
		</div>
	);
};

export default Overview;
