# CoreIOT configuration (T11, T12, T13)

| File | What it is |
|---|---|
| `smart_desk_dashboard.json` | Dashboard export (T11) — *Dashboards → ⋮ → Export* |
| `smart_desk_rulechain.json` | Rule chain export (T12, T13) — *Rule chains → ⋮ → Export* |
| `device_profile.json` | Device profile export — *Profiles → Device profiles → ⋮ → Export* |
| `scripts/*.js` | Scripts pasted into the rule-chain nodes, kept here for review and version control |

The Discord webhook URL is **not** stored in this repository; it is typed directly into the
REST API Call node on CoreIOT (T13 alerts go to a Discord channel). In `smart_desk_rulechain.json` the
URL is replaced by `https://discord.com/api/webhooks/<WEBHOOK_ID>/<WEBHOOK_TOKEN>`; after importing,
open the **Send Discord** node and paste the real webhook URL.

The device uses the `default` device profile, which routes messages to the **Root Rule Chain**;
the T12/T13 nodes are added directly to that chain.
