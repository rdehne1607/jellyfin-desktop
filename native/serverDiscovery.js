// The setup page runs before Jellyfin Web or its input plugin is loaded.
(function () {
    const list = document.getElementById('nearby');
    const refresh = document.getElementById('refresh');
    const address = document.getElementById('address');
    const title = document.getElementById('nearby-title');
    title.textContent = 'Local servers';
    refresh.title = 'Search again';
    refresh.setAttribute('aria-label', refresh.title);

    async function search() {
        if (refresh.disabled || isConnecting) return;
        const refocusing = document.activeElement === refresh;
        refresh.disabled = true;
        list.textContent = 'Looking for Jellyfin servers…';
        try {
            const servers = await window.NativeShell.findServers();
            list.replaceChildren();
            for (const server of servers) {
                const option = document.createElement('button');
                option.type = 'button';
                const name = document.createElement('strong');
                name.textContent = server.Name;
                const url = document.createElement('span');
                url.textContent = server.Address;
                option.append(name, url);
                option.addEventListener('click', () => startConnecting(server.Address));
                list.append(option);
            }
            if (!servers.length) list.textContent = 'No local servers found. Enter an address below.';
            // Never replace or interrupt a manual entry in progress.
            if (!isConnecting && (refocusing && document.activeElement === document.body
                || document.activeElement === address && !address.value)) {
                (list.firstElementChild || address).focus();
            }
        } catch {
            list.textContent = 'Discovery unavailable. Enter an address below.';
        } finally {
            refresh.disabled = false;
        }
    }

    refresh.addEventListener('click', search);
    // A saved server still connects immediately. If it fails, enable discovery
    // as soon as the connection form is restored.
    if (isConnecting) {
        const observer = new MutationObserver(() => {
            if (isConnecting) return;
            observer.disconnect();
            search();
        });
        observer.observe(document.body, { attributes: true, attributeFilter: ['class'] });
    } else {
        search();
    }

    window.navigateDiscovery = command => {
        if (isConnecting || !list.getClientRects().length) return false;
        const active = document.activeElement;
        const items = [refresh, ...list.children, address].filter(item => !item.disabled);
        const index = items.indexOf(active);
        if (index < 0) return false;
        if (command === 'up' || (command === 'down' && active !== address)) {
            items[index + (command === 'up' ? -1 : 1)]?.focus();
        } else if (active !== address && (command === 'enter' || command === 'select')) {
            active.click();
        } else if (command === 'back' && active !== address) {
            address.focus();
        } else {
            return false;
        }
        return true;
    };

    document.addEventListener('keydown', event => {
        if (event.altKey || event.ctrlKey || event.metaKey) return;
        const command = { ArrowUp: 'up', ArrowDown: 'down', Escape: 'back' }[event.key];
        if (command && window.navigateDiscovery(command)) {
            event.preventDefault();
            event.stopImmediatePropagation();
        }
    }, true);
})();
