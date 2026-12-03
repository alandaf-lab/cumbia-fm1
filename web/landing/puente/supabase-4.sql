-- pocketcumbia · El puente del papa, parte 4: numeración sin huecos
-- Antes, cada canción tomaba el siguiente número de un contador, y las borradas dejaban su número ocupado.
-- Ahora el número sale de las canciones que existen, y al borrar una se recorren las demás en orden de llegada.
-- Pégalo completo en Supabase → SQL Editor → Run (una sola vez).

create or replace function public.al_subir() returns trigger
language plpgsql security definer set search_path = public as $$
declare h text := huella(); k int; c int;
begin
  if coalesce(current_setting('request.jwt.claims', true)::json ->> 'role', '') = 'anon' then
    select count(*) into k from canciones where huella = h and creada > now() - interval '1 day';
    if k >= 2 then raise exception 'Solo se pueden subir 2 canciones al día. Vuelve mañana.'; end if;
  end if;
  perform pg_advisory_xact_lock(hashtext('puente-' || new.estante));
  select count(*) + 1 into c from canciones where estante = new.estante;
  new.vol := (c - 1) / 12 + 1;
  new.pista := (c - 1) % 12 + 1;
  new.huella := h; new.creada := now(); new.reportes := 0; new.oculta := false;
  return new;
end $$;

create or replace function public.renumera(e text) returns void
language sql security definer set search_path = public as $$
  update canciones c set vol = (o.n - 1) / 12 + 1, pista = (o.n - 1) % 12 + 1
  from (select id, row_number() over (order by creada, id) as n from canciones where estante = e) o
  where c.id = o.id and (c.vol is distinct from (o.n - 1) / 12 + 1 or c.pista is distinct from (o.n - 1) % 12 + 1)
$$;

create or replace function public.al_borrar() returns trigger
language plpgsql security definer set search_path = public as $$
begin perform renumera(old.estante); return null; end $$;
create trigger al_borrar after delete on public.canciones for each row execute function public.al_borrar();

-- acomoda lo que ya está
select renumera('cumbias');
select renumera('rebajadas');
