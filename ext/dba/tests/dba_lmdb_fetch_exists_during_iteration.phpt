--TEST--
DBA LMDB: missing dba_fetch()/dba_exists() during iteration does not abort cursor txn
--EXTENSIONS--
dba
--SKIPIF--
<?php
require_once __DIR__ . '/setup/setup_dba_tests.inc';
check_skip('lmdb');
?>
--FILE--
<?php

$db_file = __DIR__ . '/dba_lmdb_fetch_exists_during_iteration.db';
@unlink($db_file);
@unlink($db_file . '-lock');
@unlink($db_file . '.lck');

$db = dba_open($db_file, 'n', 'lmdb');
var_dump(dba_firstkey($db));

dba_insert('a', '1', $db);
dba_insert('b', '2', $db);

// Missing fetches/exists during active iteration must reset, not abort, the cursor txn
var_dump(dba_firstkey($db));
var_dump(dba_fetch('missing1', $db));
var_dump(dba_fetch('missing2', $db));
var_dump(dba_exists('missing1', $db));
var_dump(dba_exists('missing2', $db));
var_dump(dba_fetch('a', $db));
var_dump(dba_nextkey($db));
var_dump(dba_nextkey($db));

// Repeated dba_firstkey() and closing mid-iteration must clean up cursor and txn
var_dump(dba_firstkey($db));
var_dump(dba_firstkey($db));
dba_close($db);

echo "Done\n";
?>
--CLEAN--
<?php
$db_file = __DIR__ . '/dba_lmdb_fetch_exists_during_iteration.db';
@unlink($db_file);
@unlink($db_file . '-lock');
@unlink($db_file . '.lck');
?>
--EXPECT--
bool(false)
string(1) "a"
bool(false)
bool(false)
bool(false)
bool(false)
string(1) "1"
string(1) "b"
bool(false)
string(1) "a"
string(1) "a"
Done
