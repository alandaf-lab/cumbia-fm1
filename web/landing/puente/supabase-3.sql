-- pocketcumbia · El puente del papa, parte 3: "¡Cumbión!"
-- Un voto por canción por persona (huella anónima). Nadie ve los números: solo el admin.
-- Pégalo completo en Supabase → SQL Editor → Run (una sola vez).

create table public.votos (
  cancion uuid references public.canciones on delete cascade,
  huella text,
  creada timestamptz not null default now(),
  primary key (cancion, huella)
);
alter table public.votos enable row level security;
create policy "el admin ve los votos" on public.votos for select to authenticated using (es_admin());
grant select on public.votos to authenticated;

create or replace function public.cumbion(cancion_id uuid) returns void
language sql security definer set search_path = public as $$
  insert into votos (cancion, huella) values (cancion_id, huella()) on conflict do nothing
$$;
grant execute on function public.cumbion(uuid) to anon, authenticated;
