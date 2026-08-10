// WIMU infrastructure: start embedded PostgreSQL (no root required)
// Usage: node start-db.js  (idempotent — safe to re-run)
const path = require('path');
const EmbeddedPostgres = require('embedded-postgres').default || require('embedded-postgres');

const DATA_DIR = path.join(__dirname, 'pgdata');
const PORT = 5432;
const USER = 'medusa';
const PASSWORD = process.env.WIMU_DB_PASSWORD;
if (!PASSWORD) {
  console.error('[pg] WIMU_DB_PASSWORD is not set (see wimu/.env.local.example)');
  process.exit(1);
}
const DB = 'medusa';

const pg = new EmbeddedPostgres({
  databaseDir: DATA_DIR,
  user: USER,
  password: PASSWORD,
  port: PORT,
  persistent: true, // keep data across restarts
  // write logs so we can debug if startup fails
  logFile: path.join(__dirname, 'postgres.log'),
});

async function main() {
  try {
    await pg.initialise();
    console.log('[pg] data directory initialised at', DATA_DIR);
  } catch (e) {
    // initialise throws if already initialised — that's fine
    if (!String(e && e.message).includes('already')) {
      console.error('[pg] initialise error:', e.message);
    }
  }

  try {
    await pg.start();
    console.log(`[pg] PostgreSQL listening on 127.0.0.1:${PORT}`);
  } catch (e) {
    if (String(e && e.message).includes('already')) {
      console.log('[pg] already running');
    } else {
      // If port is in use, it may already be running — try to connect anyway.
      console.error('[pg] start error:', e.message);
    }
  }

  // Ensure the medusa role + database exist
  const client = pg.getPgClient();
  try {
    await client.connect();
    const roles = await client.query(
      `SELECT 1 FROM pg_roles WHERE rolname = '${USER}'`
    );
    if (roles.rows.length === 0) {
      await client.query(`CREATE ROLE ${USER} LOGIN PASSWORD '${PASSWORD}'`);
      console.log(`[pg] role "${USER}" created`);
    }
    const dbs = await client.query(
      `SELECT 1 FROM pg_database WHERE datname = '${DB}'`
    );
    if (dbs.rows.length === 0) {
      await client.query(`CREATE DATABASE ${DB} OWNER ${USER}`);
      console.log(`[pg] database "${DB}" created`);
    }
  } catch (e) {
    console.error('[pg] setup error:', e.message);
  } finally {
    await client.end().catch(() => {});
  }

  console.log(`[pg] READY  →  postgres://${USER}:****@127.0.0.1:${PORT}/${DB}`);
}

main().catch((e) => {
  console.error('[pg] fatal:', e);
  process.exit(1);
});
