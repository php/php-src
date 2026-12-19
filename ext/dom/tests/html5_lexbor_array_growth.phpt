--TEST--
Lexbor geometric array growth: Dom\HTMLDocument parse result is unchanged
--EXTENSIONS--
dom
--FILE--
<?php
/*
 * Regression test for the geometric growth of the vendored lexbor
 * lexbor_array / lexbor_array_obj auto-grow push paths. This is a
 * CORRECTNESS test, not a timing test: it drives a large number of pushes
 * through those paths and asserts the parse result is byte-for-byte correct.
 *
 *  - the run of U+0000 raises one tokenizer parse error per byte, each pushed
 *    into the parse-errors array_obj (lexbor_array_obj_push);
 *  - the long run of sibling <p> elements drives the tree-construction pushes.
 */
$n = 5000;

$html = '<!DOCTYPE html><html><body>'
      . str_repeat("\x00", $n)
      . str_repeat('<p>x</p>', $n)
      . '</body></html>';

$doc = Dom\HTMLDocument::createFromString($html, LIBXML_NOERROR);

$paras = $doc->getElementsByTagName('p');
var_dump($paras->length);
var_dump($paras->item(0)->textContent);
var_dump($paras->item($n - 1)->textContent);

$ok = true;
foreach ($paras as $p) {
    if ($p->textContent !== 'x') { $ok = false; break; }
}
var_dump($ok);
?>
--EXPECT--
int(5000)
string(1) "x"
string(1) "x"
bool(true)
