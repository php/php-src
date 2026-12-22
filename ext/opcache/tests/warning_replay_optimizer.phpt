--TEST--
Opcache should record and replay optimizer warnings
--EXTENSIONS--
opcache
zend_test
--SKIPIF--
<?php
if (getenv("SKIP_PRELOAD")) {
    die("skip Not compatible with preload");
}
?>
--INI--
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit=disable
opcache.record_warnings=1
zend_test.register_warning_pass=1
--FILE--
<?php
require __DIR__ . '/warning_replay.inc';
require __DIR__ . '/warning_replay.inc';
?>
--EXPECTF--
Warning: Warning emitted by optimizer pass in %s on line 1

Warning: Unsupported declare 'unknown' in %swarning_replay.inc on line 3

Warning: Warning emitted by optimizer pass in %swarning_replay.inc on line 1

Warning: Unsupported declare 'unknown' in %swarning_replay.inc on line 3

Warning: Warning emitted by optimizer pass in %swarning_replay.inc on line 1
