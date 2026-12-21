#!/bin/sh
set -eu
psql -v ON_ERROR_STOP=1 -U postgres -d contacts -v pass="$APP_PASSWORD" <<'SQL'
CREATE ROLE directory_app LOGIN PASSWORD :'pass';
GRANT SELECT, INSERT, UPDATE, DELETE ON users, contacts, tags, contact_tags TO directory_app;
GRANT SELECT, INSERT ON logs TO directory_app;
GRANT USAGE ON ALL SEQUENCES IN SCHEMA public TO directory_app;
SQL
