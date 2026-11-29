--TEST--
Request hooks see whether they run for the worker script's own code or for a logical request
--EXTENSIONS--
zend_test
--INI--
zend_test.print_request_hooks=1
--FILE--
<?php
echo "logical request\n";
zend_test_request_boundary(level: 0);
echo "worker script\n";
zend_test_request_boundary();
echo "logical request\n";
?>
--EXPECT--
request_begin
logical request
request_end
request_begin (level 0)
worker script
request_end (level 0)
request_begin
logical request
request_end
request_shutdown
