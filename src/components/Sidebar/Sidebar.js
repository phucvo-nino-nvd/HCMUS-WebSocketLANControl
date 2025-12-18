import {
	Folder,
	HardDrive,
	Image as ImageIcon,
	Keyboard,
	LayoutDashboard,
	Lock,
	Power,
	RefreshCw,
	Video,
	Wifi
} from 'lucide-react';
import './Sidebar.css';

const Sidebar = ({ activeTab, setActiveTab, isConnected, requestConfirm }) => {
	const SidebarItem = ({ id, icon: Icon, label }) => (
		<div className={`sidebar-item ${activeTab === id ? 'active' : ''}`} onClick={() => isConnected && setActiveTab(id)}>
			<Icon size={20} /> <span>{label}</span>
		</div>
	);

	return (
		<aside className={`sidebar ${!isConnected ? 'disabled' : ''}`}>
			<div className="nav-section">
				<SidebarItem id="overview" icon={LayoutDashboard} label="Overview" />
				<SidebarItem id="process" icon={HardDrive} label="Process & Apps" />
				<SidebarItem id="stream" icon={Video} label="Live Stream" />
				<SidebarItem id="library" icon={ImageIcon} label="Library" />
				<SidebarItem id="keylogger" icon={Keyboard} label="Keylogger" />
				<SidebarItem id="files" icon={Folder} label="File Manager" />
				<SidebarItem id="wifi" icon={Wifi} label="WiFi Tools" />
			</div>
			<div className="power-zone">
				<div className="power-label">POWER CONTROL</div>
				<button onClick={() => requestConfirm('power run lock', 'Lock Target Screen')} className="pwr-btn lock">
					<Lock size={18} /> Lock
				</button>
				<button onClick={() => requestConfirm('power run restart', 'Restart Target Machine')} className="pwr-btn restart">
					<RefreshCw size={18} /> Restart
				</button>
				<button onClick={() => requestConfirm('power run shutdown', 'Shutdown Target Machine')} className="pwr-btn shutdown">
					<Power size={18} /> Shutdown
				</button>
			</div>
		</aside>
	);
};

export default Sidebar;
