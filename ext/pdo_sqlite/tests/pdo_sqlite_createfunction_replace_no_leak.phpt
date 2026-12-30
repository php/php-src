--TEST--
Pdo\Sqlite::createFunction(), createAggregate() and createCollation() free replaced callbacks
--EXTENSIONS--
pdo_sqlite
--FILE--
<?php

$db = new Pdo\Sqlite('sqlite::memory:');
$db->exec('CREATE TABLE t(x); INSERT INTO t VALUES (1), (2)');

// Re-registering the same name and arg count replaces the callback in
// SQLite, so the previous callback must be freed instead of being
// retained until the connection is closed.
$obj = new stdClass;
$ref = WeakReference::create($obj);
var_dump($db->createFunction('f', fn() => $obj, 0));
unset($obj);
gc_collect_cycles();
var_dump($ref->get() !== null);
var_dump($db->createFunction('F', fn() => 2, 0));
gc_collect_cycles();
var_dump($ref->get() === null);
var_dump($db->query('SELECT f()')->fetchColumn());

// A different arg count is a separate overload and must be retained.
$obj = new stdClass;
$ref = WeakReference::create($obj);
var_dump($db->createFunction('g', fn($a) => $obj, 1));
var_dump($db->createFunction('g', fn($a, $b) => 2, 2));
unset($obj);
gc_collect_cycles();
var_dump($ref->get() !== null);
var_dump($db->createFunction('g', fn($a) => 1, 1));
gc_collect_cycles();
var_dump($ref->get() === null);

// An aggregate replaces a scalar function with the same name and arg count.
$obj = new stdClass;
$ref = WeakReference::create($obj);
var_dump($db->createFunction('h', fn($a) => $obj, 1));
var_dump($db->createAggregate('h', fn($ctx, $row, $a) => ($ctx ?? 0) + $a, fn($ctx) => $ctx, 1));
unset($obj);
gc_collect_cycles();
var_dump($ref->get() === null);
var_dump($db->query('SELECT h(x) FROM t')->fetchColumn());

// Re-registering a collation frees the previous callback.
$obj = new stdClass;
$ref = WeakReference::create($obj);
var_dump($db->createCollation('c', fn($a, $b) => $obj ? 0 : 0));
unset($obj);
gc_collect_cycles();
var_dump($ref->get() !== null);
var_dump($db->createCollation('C', fn($a, $b) => -1));
gc_collect_cycles();
var_dump($ref->get() === null);
var_dump($db->query("SELECT 'a' < 'b' COLLATE c")->fetchColumn());

?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(true)
int(2)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
int(3)
bool(true)
bool(true)
bool(true)
bool(true)
int(1)
