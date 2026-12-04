--TEST--
MySQL PDO->prepare(), native PS, many named placeholders
--EXTENSIONS--
pdo_mysql
--SKIPIF--
<?php
require_once __DIR__ . '/inc/mysql_pdo_test.inc';
MySQLPDOTest::skip();
?>
--FILE--
<?php
require_once __DIR__ . '/inc/mysql_pdo_test.inc';
$db = MySQLPDOTest::factory();
$db->setAttribute(PDO::ATTR_EMULATE_PREPARES, false);
$db->setAttribute(PDO::ATTR_ERRMODE, PDO::ERRMODE_EXCEPTION);

$names = [];
for ($i = 0; $i < 20; $i++) {
    $names[] = ":p$i";
}
$stmt = $db->prepare('SELECT ' . implode(', ', $names));

$params = [];
foreach (array_reverse($names) as $name) {
    $params[$name] = 'v' . substr($name, 2);
}
$stmt->execute($params);
echo implode(' ', $stmt->fetch(PDO::FETCH_NUM)), "\n";

for ($i = 1; $i <= 20; $i++) {
    $stmt->bindValue($i, "n$i");
}
$stmt->execute();
echo implode(' ', $stmt->fetch(PDO::FETCH_NUM)), "\n";

unset($params[':p19']);
$params[':missing'] = 'x';
try {
    $stmt->execute($params);
} catch (PDOException $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}
?>
--EXPECT--
v0 v1 v2 v3 v4 v5 v6 v7 v8 v9 v10 v11 v12 v13 v14 v15 v16 v17 v18 v19
n1 n2 n3 n4 n5 n6 n7 n8 n9 n10 n11 n12 n13 n14 n15 n16 n17 n18 n19 n20
PDOException: SQLSTATE[HY093]: Invalid parameter number: parameter was not defined
