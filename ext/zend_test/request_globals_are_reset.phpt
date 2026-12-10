--TEST--
Request globals are reset between requests
--EXTENSIONS--
zend_test
--FILE--
<?php

/* --repeat test */
var_dump(zend_test_set_request_value(1));

?>
--EXPECT--
int(0)
