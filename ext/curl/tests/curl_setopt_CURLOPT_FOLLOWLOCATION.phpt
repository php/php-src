--TEST--
CURLOPT_FOLLOWLOCATION values
--EXTENSIONS--
curl
--SKIPIF--
<?php
include 'skipif-nocaddy.inc';
if (curl_version()['version_number'] < 0x080d00) die('skip requires curl >= 8.13.0');
?>
--FILE--
<?php

include __DIR__ . "/caddy.inc";

foreach ([
	 0,
	 CURLFOLLOW_ALL,
	 CURLFOLLOW_OBEYCODE,
	 CURLFOLLOW_FIRSTONLY
	] as $follow) {
	$ch = curl_init();
	curl_setopt($ch,CURLOPT_URL, caddy_url("/redirect"));
	curl_setopt($ch,CURLOPT_RETURNTRANSFER,true);
	var_dump(curl_setopt($ch, CURLOPT_FOLLOWLOCATION, $follow));
	var_dump(curl_exec($ch));
}
?>
--EXPECT--
bool(true)
string(0) ""
bool(true)
string(23) "Caddy is up and running"
bool(true)
string(23) "Caddy is up and running"
bool(true)
string(23) "Caddy is up and running"
