--TEST--
Opcache file cache should record and replay optimizer warnings
--EXTENSIONS--
opcache
--SKIPIF--
<?php
@mkdir(__DIR__ . '/warning_replay_optimizer_cache', 0777, true);
?>
--INI--
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit=disable
opcache.record_warnings=1
opcache.file_cache_only=1
opcache.file_cache="{PWD}/warning_replay_optimizer_cache"
--FILE--
<?php
require __DIR__ . '/warning_replay_optimizer.inc';
require __DIR__ . '/warning_replay_optimizer.inc';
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
Warning: unexpected NAN value was coerced to string in %swarning_replay_optimizer.inc on line 2

Warning: unexpected NAN value was coerced to string in %swarning_replay_optimizer.inc on line 2

Warning: unexpected NAN value was coerced to bool in %s on line %d
NANaNANbyes

Warning: unexpected NAN value was coerced to string in %swarning_replay_optimizer.inc on line 2

Warning: unexpected NAN value was coerced to string in %swarning_replay_optimizer.inc on line 2

Warning: unexpected NAN value was coerced to bool in %s on line %d
NANaNANbyes
