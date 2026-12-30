--TEST--
min()/max() with two arguments keep the first argument on ties and with NAN
--FILE--
<?php
var_dump(min(1, 1.0));
var_dump(min(1.0, 1));
var_dump(min(-0.0, 0));
var_dump(min('1', 1));
var_dump(max(1, 1.0));
var_dump(max(-0.0, 0));
var_dump(max('1', 1));
var_dump(min(NAN, 1));
var_dump(min(1, NAN));
var_dump(max(NAN, 1));
var_dump(max(1, NAN));
?>
--EXPECT--
int(1)
float(1)
float(-0)
string(1) "1"
int(1)
float(-0)
string(1) "1"
float(NAN)
int(1)
float(NAN)
int(1)
