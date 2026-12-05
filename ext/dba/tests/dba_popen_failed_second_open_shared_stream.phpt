--TEST--
Failed second dba_popen() must not close persistent stream shared with a live handle
--EXTENSIONS--
dba
--SKIPIF--
<?php
if (!in_array('flatfile', dba_handlers()) || !in_array('cdb', dba_handlers())) {
    die('skip flatfile and cdb handlers required');
}
?>
--FILE--
<?php
$f = __DIR__ . '/dba_popen_failed_second_open_shared_stream.db';
@unlink($f);

$init = dba_open($f, 'n', 'flatfile');
dba_insert('k1', 'v1', $init);
dba_close($init);

$r1 = dba_popen($f, 'wd', 'flatfile');
var_dump(@dba_popen($f, 'w-', 'cdb'));
var_dump(dba_fetch('k1', $r1));
dba_close($r1);
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/dba_popen_failed_second_open_shared_stream.db');
?>
--EXPECT--
bool(false)
string(2) "v1"
