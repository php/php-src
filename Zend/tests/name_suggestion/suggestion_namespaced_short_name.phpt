--TEST--
Levenshtein suggestion limits apply to the unqualified part of a namespaced name
--FILE--
<?php
namespace Vendor\Pkg;

function ab() {}
function helper() {}
class Db {}
class Calculator {}

function test(\Closure $c) {
    try { $c(); } catch (\Error $e) { echo $e::class, ': ', $e->getMessage(), "\n"; }
}

// Shorter than 3 characters: no suggestion, however long the namespace
test(fn() => zz());
test(fn() => \Vendor\Pkg\zz());
test(fn() => new Ab);

// Shorter than 8 characters: one edit at most
test(fn() => hlpr());
test(fn() => helpr());

// 8 characters or more: two edits at most
test(fn() => new Calclatr);
?>
--EXPECT--
Error: Call to undefined function Vendor\Pkg\zz()
Error: Call to undefined function Vendor\Pkg\zz()
Error: Class "Vendor\Pkg\Ab" not found
Error: Call to undefined function Vendor\Pkg\hlpr()
Error: Call to undefined function Vendor\Pkg\helpr() (did you mean Vendor\Pkg\helper?)
Error: Class "Vendor\Pkg\Calclatr" not found (did you mean "Vendor\Pkg\Calculator"?)
