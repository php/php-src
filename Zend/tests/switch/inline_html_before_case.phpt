--TEST--
Parse error for inline HTML before the first switch case
--FILE--
<?php
switch (0): ?>  <?php
case 0:
    break;
endswitch;
?>
--EXPECTF--
Parse error: syntax error, unexpected inline HTML "  ", expecting "endswitch" or "case" or "default" in %s on line %d
