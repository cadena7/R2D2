#!/bin/sh
# Ejecutar en la computadora definitiva, con python3-venv disponible.
set -eu
cd "$(dirname "$0")"
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements.txt
