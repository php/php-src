--TEST--
getmxrr() with multiple MX records
--SKIPIF--
<?php require "skipif.inc"; ?>
--FILE--
<?php
var_dump(getmxrr('multimx.basic.dnstest.php.net', $hosts, $weights));
$records = array_combine($hosts, $weights);
asort($records);
var_dump($records);
?>
--EXPECT--
bool(true)
array(3) {
  ["mx1.basic.dnstest.php.net"]=>
  int(10)
  ["mail.example.com"]=>
  int(20)
  ["multimx.basic.dnstest.php.net"]=>
  int(30)
}
