CREATE TABLE IF NOT EXISTS users (
 id serial PRIMARY KEY, login varchar(64) UNIQUE NOT NULL, password_hash text NOT NULL,
 session_hash text, expires timestamptz
);
CREATE TABLE IF NOT EXISTS contacts (
 id serial PRIMARY KEY, owner_id int NOT NULL REFERENCES users ON DELETE CASCADE,
 name varchar(120) NOT NULL, phone varchar(40) NOT NULL, extra varchar(40) NOT NULL,
 email varchar(200) NOT NULL, telegram varchar(120) NOT NULL, whatsapp varchar(40) NOT NULL,
 maxlink varchar(300) NOT NULL, company varchar(120) NOT NULL, note varchar(1000) NOT NULL,
 favorite boolean NOT NULL DEFAULT false, UNIQUE(owner_id,id)
);
CREATE TABLE IF NOT EXISTS tags (
 id serial PRIMARY KEY, owner_id int NOT NULL REFERENCES users ON DELETE CASCADE,
 label varchar(40) NOT NULL, UNIQUE(owner_id,label), UNIQUE(owner_id,id)
);
-- Общий owner_id не позволяет прикрепить чужой тег к контакту.
CREATE TABLE IF NOT EXISTS contact_tags (
 owner_id int NOT NULL, contact_id int NOT NULL, tag_id int NOT NULL,
 PRIMARY KEY (contact_id,tag_id),
 FOREIGN KEY (owner_id,contact_id) REFERENCES contacts(owner_id,id) ON DELETE CASCADE,
 FOREIGN KEY (owner_id,tag_id) REFERENCES tags(owner_id,id) ON DELETE CASCADE
);
CREATE TABLE IF NOT EXISTS logs (
 id serial PRIMARY KEY, owner_id int NOT NULL REFERENCES users ON DELETE CASCADE,
 action text NOT NULL, created_at timestamptz DEFAULT now()
);
