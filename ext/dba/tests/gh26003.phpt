--TEST--
GH-26003: Use-after-free when a key element's __toString() closes the DBA connection
--EXTENSIONS--
dba
--SKIPIF--
<?php
$handler = "flatfile";
require_once __DIR__ . '/skipif.inc';
?>
--FILE--
<?php
class Closer {
    public function __toString(): string {
        global $db;
        echo "closing\n";
        dba_close($db);
        return "name";
    }
}

$file = __DIR__ . '/gh26003.db';

foreach (['dba_open', 'dba_popen'] as $open) {
    foreach (['dba_insert', 'dba_replace', 'dba_exists', 'dba_fetch', 'dba_delete'] as $function) {
        echo "$open(), $function():\n";
        $db = $open($file, 'c', 'flatfile');
        $key = ['group', new Closer];
        try {
            if ($function === 'dba_insert' || $function === 'dba_replace') {
                var_dump($function($key, 'value', $db));
            } else {
                var_dump($function($key, $db));
            }
        } catch (Error $e) {
            echo $e::class, ": ", $e->getMessage(), PHP_EOL;
        }
    }
}
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/gh26003.db');
@unlink(__DIR__ . '/gh26003.db.lck');
?>
--EXPECT--
dba_open(), dba_insert():
closing
Error: DBA connection has already been closed
dba_open(), dba_replace():
closing
Error: DBA connection has already been closed
dba_open(), dba_exists():
closing
Error: DBA connection has already been closed
dba_open(), dba_fetch():
closing
Error: DBA connection has already been closed
dba_open(), dba_delete():
closing
Error: DBA connection has already been closed
dba_popen(), dba_insert():
closing
Error: DBA connection has already been closed
dba_popen(), dba_replace():
closing
Error: DBA connection has already been closed
dba_popen(), dba_exists():
closing
Error: DBA connection has already been closed
dba_popen(), dba_fetch():
closing
Error: DBA connection has already been closed
dba_popen(), dba_delete():
closing
Error: DBA connection has already been closed
