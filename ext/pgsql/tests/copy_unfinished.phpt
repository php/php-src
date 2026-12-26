--TEST--
A connection left in a COPY does not hang when it is used again or closed
--EXTENSIONS--
pgsql
--SKIPIF--
<?php include("inc/skipif.inc"); ?>
--INI--
error_reporting=E_ALL & ~E_NOTICE
--FILE--
<?php

include('inc/config.inc');

$leftovers = [
    'COPY OUT' => 'COPY t TO STDOUT',
    'COPY IN' => 'COPY t FROM STDIN',
];

$calls = [
    'pg_query' => fn($db) => pg_query($db, 'SELECT 1'),
    'pg_query_params' => fn($db) => pg_query_params($db, 'SELECT $1::int', [1]),
    'pg_prepare' => fn($db) => pg_prepare($db, '', 'SELECT 1'),
    'pg_execute' => fn($db) => pg_execute($db, 'stmt', []),
    'pg_copy_to' => fn($db) => pg_copy_to($db, 't'),
    'pg_copy_from' => fn($db) => pg_copy_from($db, 't', ['42']),
    'pg_insert' => fn($db) => pg_insert($db, 't', ['i' => 42], PGSQL_DML_EXEC | PGSQL_DML_ESCAPE),
    'pg_cancel_query' => fn($db) => pg_cancel_query($db) && pg_send_query($db, 'SELECT 1'),
    'pg_close' => fn($db) => pg_close($db),
];

function connect() {
    global $conn_str;

    $db = pg_connect($conn_str, PGSQL_CONNECT_FORCE_NEW);
    pg_query($db, 'CREATE TEMP TABLE t(i int)');
    pg_query($db, 'INSERT INTO t VALUES (42)');
    pg_prepare($db, 'stmt', 'SELECT 1');

    return $db;
}

foreach ($calls as $name => $call) {
    foreach ($leftovers as $leftover => $sql) {
        $db = connect();
        pg_query($db, $sql);
        echo "$name after $leftover: ";
        var_dump($call($db) !== false);
    }
}

echo "Resetting a persistent connection after COPY OUT: ";
$db = pg_pconnect($conn_str);
pg_query($db, 'COPY (SELECT 1) TO STDOUT');
var_dump(pg_pconnect($conn_str, PGSQL_CONNECT_FORCE_NEW) !== false);

echo "An abandoned COPY IN is not committed: ";
$db = connect();
pg_query($db, 'COPY t FROM STDIN');
pg_put_line($db, "43\n");
var_dump(pg_copy_to($db, 't'));
?>
--EXPECT--
pg_query after COPY OUT: bool(true)
pg_query after COPY IN: bool(true)
pg_query_params after COPY OUT: bool(true)
pg_query_params after COPY IN: bool(true)
pg_prepare after COPY OUT: bool(true)
pg_prepare after COPY IN: bool(true)
pg_execute after COPY OUT: bool(true)
pg_execute after COPY IN: bool(true)
pg_copy_to after COPY OUT: bool(true)
pg_copy_to after COPY IN: bool(true)
pg_copy_from after COPY OUT: bool(true)
pg_copy_from after COPY IN: bool(true)
pg_insert after COPY OUT: bool(true)
pg_insert after COPY IN: bool(true)
pg_cancel_query after COPY OUT: bool(true)
pg_cancel_query after COPY IN: bool(true)
pg_close after COPY OUT: bool(true)
pg_close after COPY IN: bool(true)
Resetting a persistent connection after COPY OUT: bool(true)
An abandoned COPY IN is not committed: array(1) {
  [0]=>
  string(3) "42
"
}
