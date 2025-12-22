import { AlertTriangle } from 'lucide-react';
import './ConfirmModal.css';

const ConfirmModal = ({ showConfirm, setShowConfirm, pendingAction, confirmAction }) => {
	if (!showConfirm) return null;

	return (
		<div className="modal-overlay fade-in">
			<div className="confirm-box">
				<div className="confirm-icon">
					<AlertTriangle size={40} />
				</div>
				<h3>System Warning</h3>
				<p>Are you sure you want to execute <b>{pendingAction.label}</b>?</p>
				<p className="sub-text">This action may interrupt remote connection.</p>

				<div className="confirm-actions">
					<button className="btn-cancel" onClick={() => setShowConfirm(false)}>Cancel</button>
					<button className="btn-confirm" onClick={confirmAction}>CONFIRM EXECUTION</button>
				</div>
			</div>
		</div>
	);
};

export default ConfirmModal;
