--TEST--
GHSA-m3cg-vcm6-v2vc (escapeshellarg()/escapeshellcmd() keep a partial multibyte character across calls)
--SKIPIF--
<?php
if (!setlocale(LC_CTYPE, 'C.UTF-8', 'C.utf8')) die('skip C.UTF-8 locale not available');
?>
--FILE--
<?php
setlocale(LC_CTYPE, 'C.UTF-8', 'C.utf8');

var_dump(bin2hex(escapeshellarg("file\xE3\x81")));
/* leaves \xC3 pending, which must not affect the following calls */
var_dump(escapeshellarg("file\xC3"));
var_dump(escapeshellarg("/etc/passwd"));
var_dump(escapeshellcmd("ls -la; rm -rf /"));
var_dump(bin2hex(escapeshellarg("\xA9 x")));
?>
--EXPECT--
string(12) "2766696c6527"
string(6) "'file'"
string(13) "'/etc/passwd'"
string(17) "ls -la\; rm -rf /"
string(8) "27207827"
