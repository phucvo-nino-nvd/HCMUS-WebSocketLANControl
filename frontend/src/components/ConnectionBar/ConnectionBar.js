import { Activity, Power } from 'lucide-react';
import './ConnectionBar.css';

const ConnectionBar = ({ ip, port, disconnect }) => {
	return (
		<header className="navbar">
			<div className="logo">
				<Activity color="var(--accent)" />
				<span>GHOST<small>RAT</small></span>
			</div>

			<div className="connection-bar">
				<div className="connected-info">
					<div className="status-dot"></div>
					<span>Connected: <b>{ip}:{port}</b></span>
				</div>
				<button className="btn-disconnect" onClick={disconnect}>
					<Power size={16} /> Disconnect
				</button>
			</div>
			<div className="connection-pulse"></div>
		</header>
	);
};

export default ConnectionBar;
