--TEST--
GH-24113 (ftp:// wrapper connects to the host advertised in the PASV reply), use_pasv_address option
--SKIPIF--
<?php
if (array_search('ftp',stream_get_wrappers()) === FALSE) die("skip ftp wrapper not available.");
if (!function_exists('pcntl_fork')) die("skip pcntl_fork() not available.");
if (!@stream_socket_server("tcp://127.0.0.2:0")) die("skip cannot listen on 127.0.0.2");
?>
--INI--
default_socket_timeout=5
--FILE--
<?php

$pasv_address = "127,0,0,2";
$pasv_listen_address = "127.0.0.2";
require __DIR__ . "/../../../ftp/tests/server.inc";

$context = stream_context_create(["ftp" => ["use_pasv_address" => true]]);
var_dump(file_get_contents("ftp://127.0.0.1:$port/pasvaddress", false, $context));
?>
--EXPECT--
string(17) "sent by 127.0.0.2"
