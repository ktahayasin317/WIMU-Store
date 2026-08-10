#!/usr/bin/env bash
# ============================================================
#  WIMU — Tek komutla tüm siteyi başlat
#  Kullanım:  ./start.sh        (başlat)
#             ./start.sh stop   (durdur)
#             ./start.sh status (durum kontrol)
# ============================================================
set -e

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
LOG_DIR="$ROOT/../.infra/logs"
mkdir -p "$LOG_DIR"

export PATH="$HOME/.local/bin:$PATH"

PG_DATA="$ROOT/../.infra/db/pgdata"
PG_BIN="$ROOT/../.infra/db/node_modules/@embedded-postgres/linux-x64/native/bin"

# Gizli ayarlar .env.local dosyasından okunur (bkz. .env.local.example)
if [ -f "$ROOT/.env.local" ]; then
  set -a
  . "$ROOT/.env.local"
  set +a
fi

# Storefront env değişkenleri
export NEXT_PUBLIC_MEDUSA_BACKEND_URL=http://localhost:9000
export NEXT_PUBLIC_DEFAULT_REGION="${NEXT_PUBLIC_DEFAULT_REGION:-tr}"

is_running() { ss -tln 2>/dev/null | grep -q ":$1"; }

stop_all() {
  echo "⏹  Sunucular durduruluyor..."
  pkill -f "next dev" 2>/dev/null || true
  pkill -f "medusa develop" 2>/dev/null || true
  pkill -f "medusa dev" 2>/dev/null || true
  "$PG_BIN/pg_ctl" -D "$PG_DATA" stop -m fast 2>/dev/null || true
  echo "✅ Durduruldu."
}

start_all() {
  echo "🚀 WIMU başlatılıyor..."

  if [ ! -f "$PG_DATA/PG_VERSION" ]; then
    echo "  ❌ Veritabanı kurulu değil. Önce README.md içindeki kurulum adımlarını uygula."
    exit 1
  fi
  if [ -z "${NEXT_PUBLIC_MEDUSA_PUBLISHABLE_KEY:-}" ]; then
    echo "  ⚠️  NEXT_PUBLIC_MEDUSA_PUBLISHABLE_KEY boş: mağaza açılmaz. Anahtarı admin panelinden alıp .env.local dosyasına yaz."
  fi

  # 1) PostgreSQL
  if is_running 5432; then
    echo "  [1/3] PostgreSQL: zaten çalışıyor"
  else
    echo "  [1/3] PostgreSQL başlatılıyor..."
    "$PG_BIN/pg_ctl" -D "$PG_DATA" -l "$PG_DATA/postgres.log" start >/dev/null 2>&1
    echo "       ✅ PostgreSQL hazır (127.0.0.1:5432)"
  fi

  # 2) Medusa backend + admin paneli
  if is_running 9000; then
    echo "  [2/3] Backend: zaten çalışıyor"
  else
    echo "  [2/3] Backend başlatılıyor..."
    (cd "$ROOT/apps/backend" && nohup npx medusa develop > "$LOG_DIR/backend.log" 2>&1 &)
    for i in $(seq 1 30); do
      is_running 9000 && break
      sleep 2
    done
    if is_running 9000; then
      echo "       ✅ Backend hazır → http://localhost:9000 (admin: /app)"
    else
      echo "       ⚠️  Backend başlamadı, log: $LOG_DIR/backend.log"
    fi
  fi

  # 3) Storefront
  if is_running 8000; then
    echo "  [3/3] Storefront: zaten çalışıyor"
  else
    echo "  [3/3] Storefront başlatılıyor..."
    (cd "$ROOT/apps/storefront" && nohup npx next dev --turbopack -p 8000 > "$LOG_DIR/storefront.log" 2>&1 &)
    for i in $(seq 1 30); do
      is_running 8000 && break
      sleep 2
    done
    if is_running 8000; then
      echo "       ✅ Storefront hazır → http://localhost:8000"
    else
      echo "       ⚠️  Storefront başlamadı, log: $LOG_DIR/storefront.log"
    fi
  fi

  echo ""
  echo "══════════════════════════════════════════════════"
  echo "   WIMU HAZIR! 🌟"
  echo "   • Mağaza:      http://localhost:8000"
  echo "   • Admin panel: http://localhost:9000/app"
  echo "══════════════════════════════════════════════════"
}

status_all() {
  echo "PostgreSQL (5432): $(is_running 5432 && echo '✅' || echo '❌')"
  echo "Backend    (9000): $(is_running 9000 && echo '✅' || echo '❌')"
  echo "Storefront (8000): $(is_running 8000 && echo '✅' || echo '❌')"
}

case "${1:-start}" in
  start)  start_all ;;
  stop)   stop_all ;;
  status) status_all ;;
  *) echo "Kullanım: $0 [start|stop|status]" ;;
esac
