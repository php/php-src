--TEST--
pcntl_unshare() with CLONE_NEWUSER
--EXTENSIONS--
pcntl
posix
--SKIPIF--
<?php
if (!function_exists("pcntl_unshare")) die("skip pcntl_unshare is not available");
if (!defined("CLONE_NEWUSER")) die("skip flag unavailable");
try {
    if (!@pcntl_unshare(CLONE_NEWUSER)) {
        die("skip CLONE_NEWUSER unavailable: " . pcntl_strerror(pcntl_get_last_error()));
    }
} catch (ValueError) {
    die("skip CLONE_NEWUSER unsupported by the kernel");
}
if (getenv("SKIP_REPEAT")) die("skip cannot be repeated");
?>
--FILE--
<?php

$olduid = posix_getuid();
pcntl_unshare(CLONE_NEWUSER);
$newuid = posix_getuid();
var_dump($olduid === $newuid);
?>
--EXPECT--
bool(false)
