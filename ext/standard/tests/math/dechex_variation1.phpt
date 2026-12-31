--TEST--
Test dechex() function : usage variations - different data types as $num arg
--INI--
precision=14
--SKIPIF--
<?php
if (PHP_INT_SIZE != 4) die("skip this test is for 32bit platform only");
?>
--FILE--
<?php
echo "*** Testing dechex() : usage variations ***\n";

$inputs = [
       // int data
/*1*/  0,
       1,
       12345,
       -2345,
       4294967295,  // largest decimal
       4294967296,

       // float data
/* 7*/ 12.3456789000e10,

       // empty data
/* 8*/ "",
       '',
];

// loop through each element of $inputs to check the behaviour of dechex()
foreach ($inputs as $i => $input) {
    $iterator = $i + 1;
    echo "\n-- Iteration $iterator --\n";
    try {
        var_dump(dechex($input));
    } catch (TypeError $exception) {
        echo $exception->getMessage() . "\n";
    }
}

?>
--EXPECT--
*** Testing dechex() : usage variations ***

-- Iteration 1 --
string(1) "0"

-- Iteration 2 --
string(1) "1"

-- Iteration 3 --
string(4) "3039"

-- Iteration 4 --
string(8) "fffff6d7"

-- Iteration 5 --
dechex(): Argument #1 ($num) must be of type int, float given

-- Iteration 6 --
dechex(): Argument #1 ($num) must be of type int, float given

-- Iteration 7 --
dechex(): Argument #1 ($num) must be of type int, float given

-- Iteration 8 --
dechex(): Argument #1 ($num) must be of type int, string given

-- Iteration 9 --
dechex(): Argument #1 ($num) must be of type int, string given
