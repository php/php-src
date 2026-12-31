--TEST--
GH-24113 (ftp:// wrapper connects to the host advertised in the PASV reply), opendir()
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

var_dump(scandir("ftp://127.0.0.1:$port/"));
?>
--EXPECT--
array(4) {
  [0]=>
  string(4) "b0rk"
  [1]=>
  string(4) "file"
  [2]=>
  string(5) "file1"
  [3]=>
  string(5) "file1"
}
