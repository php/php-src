--TEST--
GH-24113 (ftp:// wrapper connects to the host advertised in the PASV reply)
--SKIPIF--
<?php
if (array_search('ftp',stream_get_wrappers()) === FALSE) die("skip ftp wrapper not available.");
if (!function_exists('pcntl_fork')) die("skip pcntl_fork() not available.");
?>
--INI--
default_socket_timeout=5
--FILE--
<?php

/* Nothing listens on this address, only on the one of the control connection. */
$pasv_address = "127,0,0,2";
require __DIR__ . "/../../../ftp/tests/server.inc";

var_dump(file_get_contents("ftp://127.0.0.1:$port/pasvaddress"));
?>
--EXPECT--
string(17) "sent by 127.0.0.1"
