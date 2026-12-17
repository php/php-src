--TEST--
GHSA-8w5p-3fr7-83xp (UTF-8 mode uses only UTF-8 for commands on a double-byte ANSI code page)
--SKIPIF--
<?php
if (PHP_OS_FAMILY !== 'Windows') die('skip only for Windows');
if (!sapi_windows_cp_is_utf8()) die('skip needs UTF-8 mode');
if (!in_array(sapi_windows_cp_get('ansi'), [932, 936, 949, 950], true)) {
    die('skip needs a double-byte ANSI code page');
}
?>
--FILE--
<?php
/* A byte that is not UTF-8 is dropped and does not switch the escaping to the ANSI code page. */
$cmd = escapeshellcmd("\u{4E01}|echo INJECTED\x81");
echo bin2hex($cmd), "\n";
echo bin2hex(escapeshellarg("\u{4E01}\\\x81")), "\n";
echo bin2hex(escapeshellarg("\xb5\xb5")), "\n";
echo shell_exec('echo ' . $cmd);

/* A command that is not UTF-8 is refused. */
var_dump(@shell_exec("echo \xb5\xb5"));
var_dump(@proc_open("echo \xb5\xb5", [1 => ['pipe', 'w']], $pipes));
?>
--EXPECTF--
e4b8815e7c6563686f20494e4a4543544544
22e4b8815c5c22
2222
%s|echo INJECTED
bool(false)
bool(false)
