--TEST--
disable_functions matches function names case-insensitively
--INI--
disable_functions=STRREV,ExIt
--FILE--
<?php
// STRREV disables strrev() despite the upper-case spelling.
var_dump(function_exists('strrev'));
// exit/die/clone cannot be disabled, whatever the case; it stays usable.
var_dump(function_exists('exit'));
echo "done\n";
?>
--EXPECTF--
Warning: Cannot disable function ExIt() in %s on line %d
bool(false)
bool(true)
done
