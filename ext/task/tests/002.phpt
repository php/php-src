--TEST--
test1() Basic test
--EXTENSIONS--
task
--FILE--
<?php
$ret = test1();

var_dump($ret);
?>
--EXPECT--
The extension task is loaded and working!
NULL
