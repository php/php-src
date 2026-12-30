<?php
/* Inputs that hide shell syntax in valid GBK characters */
function ghsa_wxf2_inputs(): array
{
    return [
        "a\x81|printf INJECTED",
        "a\x81`printf INJECTED`",
        "a\x95\x5c;printf INJECTED",
        "a\x95\x5c\xb5\x7c",
        /* The same inside quoted strings */
        "'a\x81|printf INJECTED'",
        "\"a\x81`printf INJECTED`\x95\x5c\"",
    ];
}

/* Print the escaped command and each argument the shell passed to printf */
function ghsa_wxf2_run(callable $exec): void
{
    foreach (ghsa_wxf2_inputs() as $input) {
        $escaped = escapeshellcmd($input);
        echo bin2hex($input), " -> ", bin2hex($escaped), "\n";
        $out = (string) $exec("printf '[%s]' " . $escaped);
        echo "  args: ", preg_replace_callback('/\[([^]]*)\]/', fn($m) => '[' . bin2hex($m[1]) . ']', $out), "\n";
    }
}
