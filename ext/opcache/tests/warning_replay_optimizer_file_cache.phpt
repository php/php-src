--TEST--
Opcache file cache should record and replay optimizer warnings
--EXTENSIONS--
opcache
zend_test
--SKIPIF--
<?php
if (getenv("SKIP_PRELOAD")) {
    die("skip Not compatible with preload");
}
@mkdir(__DIR__ . '/warning_replay_optimizer_cache', 0777, true);
?>
--INI--
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit=disable
opcache.record_warnings=1
zend_test.register_warning_pass=1
opcache.file_cache_only=1
opcache.file_cache="{PWD}/warning_replay_optimizer_cache"
--FILE--
<?php
require __DIR__ . '/warning_replay.inc';
require __DIR__ . '/warning_replay.inc';
?>
--CLEAN--
<?php
$cache = __DIR__ . '/warning_replay_optimizer_cache';
if (is_dir($cache)) {
    $iterator = new RecursiveIteratorIterator(
        new RecursiveDirectoryIterator($cache, FilesystemIterator::SKIP_DOTS),
        RecursiveIteratorIterator::CHILD_FIRST
    );
    foreach ($iterator as $entry) {
        $entry->isDir() ? rmdir($entry->getPathname()) : unlink($entry->getPathname());
    }
    rmdir($cache);
}
?>
--EXPECTF--
Warning: Warning emitted by optimizer pass in %s on line 1

Warning: Unsupported declare 'unknown' in %swarning_replay.inc on line 3

Warning: Warning emitted by optimizer pass in %swarning_replay.inc on line 1

Warning: Unsupported declare 'unknown' in %swarning_replay.inc on line 3

Warning: Warning emitted by optimizer pass in %swarning_replay.inc on line 1
