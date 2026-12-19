--TEST--
pcntl_unshare() with CLONE_NEWNET
--EXTENSIONS--
pcntl
posix
--SKIPIF--
<?php
if (!function_exists("pcntl_unshare")) die("skip pcntl_unshare is not available");
if (!defined("CLONE_NEWNET")) die("skip flag unavailable");
if (posix_getuid() !== 0 && !defined("CLONE_NEWUSER")) die("skip flag unavailable");
try {
    if (posix_getuid() !== 0 && !@pcntl_unshare(CLONE_NEWUSER)) {
        die("skip CLONE_NEWUSER unavailable: " . pcntl_strerror(pcntl_get_last_error()));
    }
    if (!@pcntl_unshare(CLONE_NEWNET)) {
        die("skip CLONE_NEWNET unavailable: " . pcntl_strerror(pcntl_get_last_error()));
    }
} catch (ValueError) {
    die("skip namespace unsupported by the kernel");
}
if (getenv("SKIP_ONLINE_TESTS")) die("skip online test");
if (getenv("SKIP_REPEAT")) die("skip cannot be repeated");
?>
--FILE--
<?php

if(posix_getuid() !== 0) {
    pcntl_unshare(CLONE_NEWUSER);
}

var_dump(gethostbyname('php.net'));
pcntl_unshare(CLONE_NEWNET);
var_dump(gethostbyname('php.net'));
?>
--EXPECTF--
string(%d) %s
string(7) "php.net"
