--TEST--
GH-26453: call_user_func_array() must preserve string keys from an inline array_slice()
--FILE--
<?php
function test($x = 'default', $y = 'default') {
    echo "x=$x y=$y\n";
}

$args = [0, 'y' => 'Y', 'x' => 'X'];
call_user_func_array('test', array_slice($args, 1, 2));
call_user_func_array('test', array_slice($args, 1, 1));

foreach ([[0, 'z' => 'Z'], [0, 'y' => 'Y', 'X']] as $args) {
    try {
        call_user_func_array('test', array_slice($args, 1, 2));
    } catch (Error $e) {
        echo $e->getMessage(), "\n";
    }
}
?>
--EXPECT--
x=X y=Y
x=default y=Y
Unknown named parameter $z
Cannot use positional argument after named argument
