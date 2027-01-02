<script lang="ts">
	import type { PageData } from '../$types';
	import MQTT from './MQTT.svelte';
	import MqttConfig from './MQTTConfig.svelte';

	interface Props {
		data: PageData;
	}

	let { data }: Props = $props();
</script>

<div
	class="page-stack"
>
	<MQTT />
	<MqttConfig />
</div>
