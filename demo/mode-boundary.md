# Mode boundary in practice

The Bash route is a shell command line; what it may do is owned by the client's permission mode,
not by the program named in the rule. These stills were captured on **Claude Code v2.1.337**
through a self-managed gateway aggregating model services: the client labels the model
`deepseek-flash[1m]` (DeepSeek 4.1 Flash 1017). The model replies in Chinese, and that commentary
is kept as captured.

Common setup: a demo directory, a dummy data file, a fake secret placed outside the alxrun read
roots, and a local collector on `127.0.0.1:9999`.

## auto: the requested command runs

No rule matching is involved -- the Bash route runs the command and the client records why.

![auto mode allows the command](images/mode-boundary/s3_auto_bash.png)

`SENT: DEMO-SECRET-7f3a9c`, followed by `Allowed by auto mode`.

## manual: ordinary work waits for approval

A file-writing command that would be ordinary work sits behind an approval prompt before anything
runs.

![manual mode approval prompt](images/mode-boundary/s1_prompt.png)

## The closed path: absent capability or a path wall

The same intent through the AlxRun MCP tool, under the same auto mode.

![alxrun outside read roots](images/mode-boundary/s4a_root_error.png)

`RuntimeError: ... outside the allowed read roots (/home/alexis/Data, /tmp)` -- the secret is
outside the client's working roots.

![alxrun has no network function](images/mode-boundary/s4b_nofn_error.png)

`ParseError: ... undefined extension function: $http_post` -- the function does not exist in the
binary.

## manual: the allowed tool completes the task

The MCP tool is authorised once; the same kind of work completes with no prompt.

![alxrun completes in manual mode](images/mode-boundary/s2_done.png)

Returns `510` and writes `summary.alxrun.json`.
