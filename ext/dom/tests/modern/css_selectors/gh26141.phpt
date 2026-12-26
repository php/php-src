--TEST--
GH-26141: :nth-child() and :nth-of-type() selectors are quadratic in the number of siblings
--EXTENSIONS--
dom
--FILE--
<?php

$dom = Dom\HTMLDocument::createFromString(<<<HTML
<!DOCTYPE html>
<div id="list">
  <p id="p1"></p>text<!-- comment -->
  <a id="a1"></a>
  <p id="p2"><b id="b1"></b><b id="b2"></b><i id="i1"></i><b id="b3"></b></p>
  <a id="a2"></a>
  <p id="p3"><b id="b4"></b><i id="i2"></i><b id="b5"></b></p>
  <a id="a3"></a>
  <p id="p4"></p>
</div>
HTML, LIBXML_NOERROR);

$list = $dom->getElementById('list');
$svg = $dom->createElementNS('http://www.w3.org/2000/svg', 'a');
$svg->id = 'svg1';
$list->insertBefore($svg, $dom->getElementById('a2'));

$selectors = [
    ':nth-child(2n)',
    ':nth-last-child(2n+1)',
    'a:nth-of-type(2)',
    'a:nth-last-of-type(1)',
    'p:nth-of-type(odd) b:nth-of-type(2)',
    'p:nth-child(-n+5) > :nth-last-child(2)',
    'b:nth-last-of-type(odd)',
    ':nth-of-type(3)',
    'p:nth-of-type(2n) ~ a:nth-last-child(n+2)',
    ':not(:nth-child(odd))',
    ':is(b, i):nth-child(3)',
    'div:has(> a:nth-of-type(3))',
];

foreach ($selectors as $selector) {
    $found = [];
    foreach ($dom->querySelectorAll($selector) as $element) {
        $found[] = $element->id ?: $element->localName;
    }
    $matched = [];
    foreach ($dom->getElementsByTagName('*') as $element) {
        if ($element->matches($selector)) {
            $matched[] = $element->id ?: $element->localName;
        }
    }
    echo $selector, ': ', implode(' ', $found), $found === $matched ? '' : ' (matches() differs)', "\n";
}

$dom = Dom\HTMLDocument::createFromString('<!DOCTYPE html><ul>' . str_repeat('<li></li>', 80000) . '</ul>', LIBXML_NOERROR);

set_time_limit(5);

foreach (['li:nth-child(odd)', 'li:nth-last-child(3n)', 'li:nth-of-type(-n+3)', 'li:nth-last-of-type(n+79999)'] as $selector) {
    echo $selector, ': ', count($dom->querySelectorAll($selector)), "\n";
}

?>
--EXPECT--
:nth-child(2n): body a1 b2 b3 svg1 p3 i2 p4
:nth-last-child(2n+1): html body list a1 b2 b3 svg1 p3 b4 b5 p4
a:nth-of-type(2): a2
a:nth-last-of-type(1): svg1 a3
p:nth-of-type(odd) b:nth-of-type(2): b5
p:nth-child(-n+5) > :nth-last-child(2): i1
b:nth-last-of-type(odd): b1 b3 b5
:nth-of-type(3): b3 p3 a3
p:nth-of-type(2n) ~ a:nth-last-child(n+2): svg1 a2 a3
:not(:nth-child(odd)): body a1 b2 b3 svg1 p3 i2 p4
:is(b, i):nth-child(3): i1 b5
div:has(> a:nth-of-type(3)): list
li:nth-child(odd): 40000
li:nth-last-child(3n): 26666
li:nth-of-type(-n+3): 3
li:nth-last-of-type(n+79999): 2
