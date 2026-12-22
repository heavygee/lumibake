"""PyInstaller entrypoint for the Windows tray app."""

from lumibake_app.app import main

if __name__ == "__main__":
    raise SystemExit(main())
