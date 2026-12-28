-- A comment
CREATE TABLE points (
    id INTEGER PRIMARY KEY,
    name VARCHAR(20) NOT NULL DEFAULT 'none'
);

/* Several
   lines */
SELECT p.name, COUNT(*) AS number
FROM points p
LEFT JOIN "other table" o ON o.id = p.id
WHERE p.id >= 10.5
GROUP BY p.name;
