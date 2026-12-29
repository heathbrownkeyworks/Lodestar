<script>
  // Biggie Traits' mortgage papers: five figures, and Pay and Close. Pay is only there when it is time to pay
  // (the mod gave a pay key); it does not close the papers: the script pays and sends the figures again, or says
  // there is too little gold.
  //   menu       the plugin's { installments, installmentAmount, totalDebt, amountPaid, remaining,
  //              canPay, serial } (docs/contracts/uiext.md, kind "mortgage")
  //   sent       the answer is on its way: nothing more is taken
  //   say        (text, final): "pay", which stays, or "close"
  //   hints      what the keys do here, for the bar at the foot (bind it)
  //
  // Left and right choose a button; accept presses it; cancel and Escape close. The debt shows as a bar of what is
  // paid.
  import { figure } from '@lodestar/ui';
  import Dialog from '@lodestar/ui/Dialog.svelte';
  import Button from '@lodestar/ui/Button.svelte';

  let { menu, sent = false, say, hints = $bindable([]) } = $props();

  let button = $state(0); // 0 Pay (when there is one), else Close
  const buttons = $derived(menu.canPay ? ['pay', 'close'] : ['close']);
  const which = $derived(buttons[Math.min(button, buttons.length - 1)]);
  const share = $derived(menu.totalDebt > 0 ? Math.min(1, Math.max(0, menu.amountPaid / menu.totalDebt)) : 1);

  function press(what) {
    if (sent) return;
    say?.(what, what === 'close');
  }

  export function act(action, event) {
    if (action === 'cancel' || action === 'back') {
      if (!event.repeat) press('close');
      return;
    }
    if (event.repeat) return;
    if (action === 'left' && button > 0) button -= 1;
    else if (action === 'right' && button < buttons.length - 1) button += 1;
    else if (action === 'accept') press(which);
  }

  $effect(() => {
    hints = [{ action: 'accept', label: which === 'pay' ? 'Pay' : 'Close', onpick: () => press(which) }, { action: 'cancel', label: 'Close', onpick: () => press('close') }];
  });

  const rows = $derived([
    ['Installments', figure(menu.installments)],
    ['Each installment', `${figure(menu.installmentAmount)} gold`],
    ['Total debt', `${figure(menu.totalDebt)} gold`],
    ['Paid so far', `${figure(menu.amountPaid)} gold`],
    ['Still owed', `${figure(menu.remaining)} gold`],
  ]);
</script>

<Dialog art="note" kicker="Homeowner" title="Mortgage papers" width={640}>
  <dl class="papers">
    {#each rows as [name, value], at}
      <div class="line" class:total={at === 4}><dt>{name}</dt><dd>{value}</dd></div>
    {/each}
  </dl>
  <div class="bar" aria-hidden="true"><span style:width="{Math.round(share * 100)}%"></span></div>
  <div class="side">
    {#if menu.canPay}
      <span class="button">
        <Button label="Pay" kind="action" selected={which === 'pay'} onpick={() => press('pay')} />
      </span>
    {/if}
    <span class="button">
      <Button label="Close" kind="ghost" selected={which === 'close'} onpick={() => press('close')} />
    </span>
  </div>
</Dialog>

<style>
  .papers {
    margin: 0;
    padding: 0 var(--ls-s4);
    text-align: left;
  }

  .line {
    display: flex;
    align-items: baseline;
    justify-content: space-between;
    gap: var(--ls-s4);
    padding: var(--ls-s2) 0;
    border-bottom: 1px solid var(--ls-hairline);
  }

  dt {
    flex: none;
    font-size: var(--ls-text-small);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  dd {
    margin: 0;
    min-width: 0;
    font-size: var(--ls-text-subhead);
    color: var(--ls-ink);
    overflow-wrap: anywhere;
    text-align: right;
  }

  .total dd {
    color: var(--ls-warm);
  }

  .bar {
    height: calc(var(--u) * 6);
    margin: var(--ls-s4) var(--ls-s4) 0;
    background: rgba(255, 255, 255, .08);
  }

  .bar span {
    display: block;
    height: 100%;
    background: var(--ls-ice);
  }

  .side {
    display: flex;
    justify-content: center;
    margin-top: var(--ls-s5);
  }

  .button {
    display: flex;
    align-items: center;
    margin: 0 calc(var(--u) * 12);
  }

  .button :global(.cap) {
    margin-left: var(--ls-s2);
  }
</style>
