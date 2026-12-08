CREATE TABLE IF NOT EXISTS inodes (
    token TEXT NOT NULL,
    ino   BIGINT NOT NULL,
    mode  INTEGER NOT NULL,
    size  BIGINT NOT NULL DEFAULT 0,
    nlink INTEGER NOT NULL DEFAULT 1,
    data  BYTEA NOT NULL,
    PRIMARY KEY (token, ino)
);

CREATE TABLE IF NOT EXISTS dentries (
    token  TEXT NOT NULL,
    parent BIGINT NOT NULL,
    name   TEXT NOT NULL,
    ino    BIGINT NOT NULL,
    PRIMARY KEY (token, parent, name)
);

CREATE TABLE IF NOT EXISTS meta (
    token    TEXT PRIMARY KEY,
    next_ino BIGINT NOT NULL
);
