from datetime import timedelta

DOMAIN = "shutters_dongle"

SCAN_INTERVAL = timedelta(seconds=60)
BACKUP_REFRESH = timedelta(hours=1)
RESTORE_CODE_MARGIN = 16
MIN_STEP = 5
SMALL_MOVE_REFRESH = 1.0

GITHUB_REPO = "Endruch/Shutters-dongle"

PROTO_SOMFY = 0
