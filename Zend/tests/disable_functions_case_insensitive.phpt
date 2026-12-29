--TEST--
disable_functions matches function names case-insensitively
--INI--
disable_functions=STRREV,sTr_RoT13
--FILE--
<?php
// Function names are case-insensitive, so a non-lowercase spelling in
// disable_functions must still disable the function.
var_dump(function_exists('strrev'));
var_dump(function_exists('str_rot13'));
echo "done\n";
?>
--EXPECT--
bool(false)
bool(false)
done
