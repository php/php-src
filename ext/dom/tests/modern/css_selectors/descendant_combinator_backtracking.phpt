--TEST--
CSS Selectors - Descendant combinator stops retrying once a compound has no ancestor left
--EXTENSIONS--
dom
--FILE--
<?php

$cases = [
    ['<div class=a><div class=b><div class=b><p class=c></p></div></div></div>', '.a > .b .c'],
    ['<div class=a></div><div class=b><div class=b><p class=c></p></div></div>', '.a + .b .c'],
    ['<div class=a></div><div></div><div class=b><div class=b><p class=c></p></div></div>', '.a ~ .b .c'],
    ["<div class='a b'><div class=a><p class=c></p></div></div>", '.a.b .c'],
    ["<div class=a><div class='a d'><p class=c></p></div></div>", '.a:not(.d) .c'],
    ['<div class=b><div class=a><p></p></div></div>', 'div:is(.z .a, .b) p'],
    ['<div class=x><div class=y><div class=x><p class=c></p></div></div></div>', '.x .y .x .c'],
    ['<div class=x><div class=y><div class=x><p class=c></p></div></div></div>', '.y .x .y .c'],
    ['<div class=x><div class=p><div class=q><div class=q><b class=z></b><span class=z></span></div></div></div></div>', ':nth-child(1 of .x > .p .q .z)'],
    ['<div class=x><div class=p><div class=q><div class=q><b class=z></b><span class=z></span></div></div></div></div>', 'span:nth-child(2 of .x > .p .q .z)'],
    ['<div class=a><div class=a><p class=a></p></div></div>', '.z .a .a, .a'],
    ['<div class=a><div class=a><p class=a></p></div></div>', '.z .a .a, .a .a'],
    ['<div class=a><div class=a><p class=a></p></div></div>', ':is(.z .a .a, p)'],
    ['<div class=a><div class=a><p class=a></p></div></div>', ':not(.z .a .a, div)'],
    ['<div class=a><div class=a><p class=a></p></div></div>', ':nth-child(1 of .z .a .a, p)'],
    ['<div class=a><div class=a><p class=a></p></div></div>', 'div:has(> p:is(.z .a, .a))'],
];

foreach ($cases as [$html, $selector]) {
    $dom = Dom\HTMLDocument::createFromString('<!DOCTYPE html>' . $html, LIBXML_NOERROR);
    echo $selector, ': ', $dom->body->querySelectorAll($selector)->length, "\n";
}

$dom = Dom\HTMLDocument::createFromString(str_repeat('<div class="a">', 1000), LIBXML_NOERROR);
var_dump($dom->querySelectorAll('.z .a .a .a')->length);

?>
--EXPECT--
.a > .b .c: 1
.a + .b .c: 1
.a ~ .b .c: 1
.a.b .c: 1
.a:not(.d) .c: 1
div:is(.z .a, .b) p: 1
.x .y .x .c: 1
.y .x .y .c: 0
:nth-child(1 of .x > .p .q .z): 1
span:nth-child(2 of .x > .p .q .z): 1
.z .a .a, .a: 3
.z .a .a, .a .a: 2
:is(.z .a .a, p): 1
:not(.z .a .a, div): 1
:nth-child(1 of .z .a .a, p): 1
div:has(> p:is(.z .a, .a)): 1
int(0)
