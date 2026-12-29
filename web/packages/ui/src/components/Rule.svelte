<script>
  // A rule that fades out at both ends. mark puts the lodestar's diamond in the middle of it, with a small
  // stud of gold at each side.
  let { mark = false, soft = false } = $props();
</script>

<div class="rule" class:soft role="separator">
  {#if mark}
    <span class="line toward"></span>
    <span class="stud"></span>
    <span class="diamond"></span>
    <span class="stud"></span>
    <span class="line away"></span>
  {:else}
    <span class="line whole"></span>
  {/if}
</div>

<style>
  .rule {
    display: flex;
    align-items: center;
    width: 100%;
    height: calc(var(--u) * 9);
  }

  .line {
    flex: 1;
    height: 1px;
  }

  .whole {
    background: var(--ls-rule);
  }

  .soft .whole {
    background: var(--ls-rule-soft);
  }

  .toward {
    background: linear-gradient(90deg, var(--ls-metal-0), var(--ls-metal));
  }

  .away {
    background: linear-gradient(90deg, var(--ls-metal), var(--ls-metal-0));
  }

  .diamond {
    flex: none;
    width: calc(var(--u) * 6);
    height: calc(var(--u) * 6);
    margin: 0 calc(var(--u) * 7);
    background: var(--ls-ink);
    transform: rotate(45deg);
    box-shadow: 0 0 calc(var(--u) * 10) var(--ls-glow-far), 0 0 calc(var(--u) * 3) rgba(255, 255, 255, .8);
  }

  .stud {
    flex: none;
    width: calc(var(--u) * 4);
    height: calc(var(--u) * 4);
    margin: 0 calc(var(--u) * 5);
    background: linear-gradient(135deg, #f2f6fb, #a4b0bf 45%, #4a5563);
    transform: rotate(45deg);
  }
</style>
