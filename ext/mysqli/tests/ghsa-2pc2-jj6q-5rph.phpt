--TEST--
GHSA-2pc2-jj6q-5rph: SQL injection with gb18030 (mysqli_real_escape_string)
--EXTENSIONS--
mysqli
--SKIPIF--
<?php
require_once 'skipifconnectfailure.inc';
require_once 'connect.inc';
mysqli_report(MYSQLI_REPORT_OFF);
$link = my_mysqli_connect($host, $user, $passwd, $db, $port, $socket);
if (!$link->set_charset('gb18030')) {
    die("skip Cannot set charset 'gb18030'");
}
?>
--FILE--
<?php
require_once 'connect.inc';
$link = my_mysqli_connect($host, $user, $passwd, $db, $port, $socket);
$link->set_charset('gb18030');

$escaped = $link->real_escape_string("\x81' OR 1=1 -- ");
var_dump(bin2hex($escaped));
var_dump($link->query("SELECT 'x' = '$escaped'")->fetch_row()[0]);

// Truncated 4 byte character.
var_dump(bin2hex($link->real_escape_string("\x81\x30\x81'")));
// Valid 2 and 4 byte characters.
var_dump(bin2hex($link->real_escape_string("\x81\x5c\x81\x30\x81\x30'")));
?>
--EXPECT--
string(30) "5c815c27204f5220313d31202d2d20"
string(1) "0"
string(14) "5c81305c815c27"
string(16) "815c813081305c27"
