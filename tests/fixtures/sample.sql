-- SQL sample
CREATE TABLE users (
    id SERIAL PRIMARY KEY,
    name VARCHAR(80) NOT NULL,
    active BOOLEAN DEFAULT true,
    created_at TIMESTAMP
);

SELECT id, name
FROM users
WHERE active = true AND name LIKE 'a%'
ORDER BY name DESC
LIMIT 10;
